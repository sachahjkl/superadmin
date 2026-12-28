#import <Foundation/Foundation.h>
#import <JavaScriptCore/JavaScriptCore.h>
#import <Security/Security.h>

#include "connection_macos.hpp"
#include "../native/bridge.h"

#include <atomic>
#include <cstring>
#include <thread>
#include <utility>

// The session can outlive the worker. Its serial delegate owns only a bounded
// queue, never a JS context, an office handle or a callback into the game.
@interface OfficeTransport : NSObject <NSURLSessionDataDelegate> {
    NSCondition *_condition;
    NSMutableArray<NSArray *> *_events;
    BOOL _closed;
}
- (NSArray *)nextEvent:(BOOL)wait;
- (void)close;
@end

@implementation OfficeTransport
- (instancetype)init {
    if ((self = [super init])) {
        _condition = [NSCondition new];
        _events = [NSMutableArray new];
    }
    return self;
}

- (void)push:(NSArray *)event {
    [_condition lock];
    while (!_closed && _events.count >= 16) [_condition wait];
    if (!_closed) [_events addObject:event];
    [_condition signal];
    [_condition unlock];
}

- (NSArray *)nextEvent:(BOOL)wait {
    [_condition lock];
    if (wait && !_closed && !_events.count)
        [_condition waitUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
    NSArray *event = _events.firstObject;
    if (event) {
        [_events removeObjectAtIndex:0];
        [_condition signal];
    }
    [_condition unlock];
    return event;
}

- (void)close {
    [_condition lock];
    _closed = YES;
    [_events removeAllObjects];
    [_condition broadcast];
    [_condition unlock];
}

- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task
    willPerformHTTPRedirection:(NSHTTPURLResponse *)response newRequest:(NSURLRequest *)request
    completionHandler:(void (^)(NSURLRequest *))completion {
    completion(nil);
    [self push:@[task.taskDescription, @"error"]];
    [task cancel];
}

- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task
    didReceiveChallenge:(NSURLAuthenticationChallenge *)challenge
    completionHandler:(void (^)(NSURLSessionAuthChallengeDisposition, NSURLCredential *))completion {
    NSString *method = challenge.protectionSpace.authenticationMethod;
    completion([method isEqualToString:NSURLAuthenticationMethodServerTrust]
        ? NSURLSessionAuthChallengePerformDefaultHandling
        : NSURLSessionAuthChallengeRejectProtectionSpace, nil);
}

- (void)URLSession:(NSURLSession *)session dataTask:(NSURLSessionDataTask *)task
    didReceiveResponse:(NSURLResponse *)response
    completionHandler:(void (^)(NSURLSessionResponseDisposition))completion {
    NSHTTPURLResponse *http = (NSHTTPURLResponse *)response;
    [self push:@[task.taskDescription, @"headers", @(http.statusCode),
                 [http valueForHTTPHeaderField:@"Content-Type"] ?: @""]];
    completion(NSURLSessionResponseAllow);
}

- (void)URLSession:(NSURLSession *)session dataTask:(NSURLSessionDataTask *)task
    didReceiveData:(NSData *)data {
    [self push:@[task.taskDescription, @"data", data]];
}

- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task
    didCompleteWithError:(NSError *)error {
    [self push:@[task.taskDescription, error ? @"error" : @"end"]];
}
@end

namespace office {
namespace {
NSString *text(SaText value) {
    if (value.size == 0) return @"";
    if (!value.data || value.size < 0) return nil;
    return [[NSString alloc] initWithBytes:value.data length:value.size encoding:NSUTF8StringEncoding];
}

NSString *text(const std::string &value) {
    return text(SaText{value.data(), static_cast<int64_t>(value.size())});
}

JSValue *bytes(JSContext *context, NSData *data) {
    if (!data) return nil;
    auto ctx = context.JSGlobalContextRef;
    auto array = JSObjectMakeTypedArray(ctx, kJSTypedArrayTypeUint8Array, data.length, nullptr);
    if (!array) return nil;
    if (data.length) {
        void *out = JSObjectGetTypedArrayBytesPtr(ctx, array, nullptr);
        if (!out) return nil;
        std::memcpy(out, data.bytes, data.length);
    }
    return [JSValue valueWithJSValueRef:array inContext:context];
}

// JavaScriptCore can move the backing store on the next API call.
NSData *copyBytes(JSValue *value, size_t limit) {
    auto ctx = value.context.JSGlobalContextRef;
    if (JSValueGetTypedArrayType(ctx, value.JSValueRef, nullptr) != kJSTypedArrayTypeUint8Array) return nil;
    auto array = JSValueToObject(ctx, value.JSValueRef, nullptr);
    size_t length = JSObjectGetTypedArrayByteLength(ctx, array, nullptr);
    if (length > limit) return nil;
    if (!length) return [NSData data];
    size_t offset = JSObjectGetTypedArrayByteOffset(ctx, array, nullptr);
    auto buffer = JSObjectGetTypedArrayBuffer(ctx, array, nullptr);
    auto base = static_cast<const char *>(JSObjectGetArrayBufferBytesPtr(ctx, buffer, nullptr));
    return base ? [NSData dataWithBytes:base + offset length:length] : nil;
}

NSString *origin(NSString *address) {
    NSURLComponents *parts = [NSURLComponents componentsWithString:address];
    NSString *scheme = parts.scheme.lowercaseString;
    if (![scheme isEqualToString:@"https"] && ![scheme isEqualToString:@"http"]) return nil;
    if (!parts.host.length || parts.user || parts.password || parts.query || parts.fragment ||
        (parts.path.length && ![parts.path isEqualToString:@"/"])) return nil;
    parts.scheme = scheme;
    parts.host = parts.host.lowercaseString;
    parts.path = @"";
    if (parts.port) {
        NSInteger port = parts.port.integerValue;
        if (port < 1 || port > 65535) return nil;
        if (port == ([scheme isEqualToString:@"https"] ? 443 : 80)) parts.port = nil;
    }
    return parts.URL.absoluteString;
}

void post(void *handle, JSValue *packet, std::function<void(std::string)> &remember) {
    NSArray *names = @[@"type", @"id", @"data", @"arg", @"extra", @"option"];
    SaPacket out{};
    SaText *fields[] = {&out.type, &out.id, &out.data, &out.arg, &out.extra, &out.option};
    __attribute__((objc_precise_lifetime)) NSMutableArray *storage = [NSMutableArray new];
    size_t remaining = 16 * 1024 * 1024;
    NSString *kind = [packet[@"type"] toString];
    for (NSUInteger i = 0; i < names.count; ++i) {
        JSValue *value = packet[names[i]];
        NSData *data;
        if (i == 2 && [kind isEqualToString:@"asset"])
            data = copyBytes(value, 4 * 1024 * 1024);
        else if (value.isString)
            data = [[value toString] dataUsingEncoding:NSUTF8StringEncoding];
        else return;
        if (!data || data.length > remaining) return;
        [storage addObject:data];
        remaining -= data.length;
        *fields[i] = {static_cast<const char *>(data.bytes), static_cast<int64_t>(data.length)};
    }
    out.epoch = [packet[@"epoch"] toNumber].longLongValue;
    out.serial = [packet[@"serial"] toNumber].longLongValue;
    out.code = [packet[@"code"] toNumber].longLongValue;
    sa_post(handle, &out);
    if (remember && [kind isEqualToString:@"ready"]) {
        remember(std::string(out.id.data, out.id.size));
        remember = {};
    }
}

id commandField(SaText field) {
    // A non-string makes admission reject malformed input. Null means an omitted field.
    return (id)text(field) ?: @NO;
}

void command(JSValue *dispatch, const SaPacket &packet) {
    [dispatch callWithArguments:@[@{@"type": @"command", @"packet": @{
        @"type": commandField(packet.type), @"id": commandField(packet.id),
        @"data": commandField(packet.data), @"arg": commandField(packet.arg),
        @"extra": commandField(packet.extra), @"option": commandField(packet.option),
        @"epoch": @(packet.epoch), @"serial": @(packet.serial), @"code": @(packet.code)
    }}]];
}

void run(const std::atomic_bool &stop, void *handle, std::string address, std::string password,
         std::function<void(std::string)> remember) {
    NSURLSessionConfiguration *config = NSURLSessionConfiguration.ephemeralSessionConfiguration;
    config.URLCache = nil;
    config.URLCredentialStorage = nil;
    config.HTTPCookieStorage = nil;
    config.HTTPShouldSetCookies = NO;
    config.requestCachePolicy = NSURLRequestReloadIgnoringLocalCacheData;
    config.HTTPMaximumConnectionsPerHost = 8;
    OfficeTransport *transport = [OfficeTransport new];
    NSOperationQueue *queue = [NSOperationQueue new];
    queue.maxConcurrentOperationCount = 1;
    NSURLSession *session = [NSURLSession sessionWithConfiguration:config delegate:transport delegateQueue:queue];
    NSMutableDictionary<NSString *, NSURLSessionDataTask *> *tasks = [NSMutableDictionary new];
    JSContext *context = [JSContext new];
    auto callback = &remember;
    context[@"macHost"] = @{
        @"origin": ^NSString *(NSString *address) { return origin(address); },
        @"now": ^double { return NSProcessInfo.processInfo.systemUptime * 1000; },
        @"encode": ^JSValue *(NSString *string) {
            return bytes(JSContext.currentContext, [string dataUsingEncoding:NSUTF8StringEncoding]);
        },
        @"decode": ^NSString *(JSValue *array) {
            NSData *data = copyBytes(array, 8 * 1024 * 1024);
            return data ? [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] : nil;
        },
        @"base64": ^NSString *(NSString *string) {
            return [[string dataUsingEncoding:NSISOLatin1StringEncoding] base64EncodedStringWithOptions:0];
        },
        @"random": ^BOOL(JSValue *array) {
            auto ctx = array.context.JSGlobalContextRef;
            if (JSValueGetTypedArrayType(ctx, array.JSValueRef, nullptr) != kJSTypedArrayTypeUint8Array) return NO;
            auto object = JSValueToObject(ctx, array.JSValueRef, nullptr);
            if (JSObjectGetTypedArrayByteLength(ctx, object, nullptr) != 16 ||
                JSObjectGetTypedArrayByteOffset(ctx, object, nullptr)) return NO;
            void *out = JSObjectGetTypedArrayBytesPtr(ctx, object, nullptr);
            return out && SecRandomCopyBytes(kSecRandomDefault, 16, out) == errSecSuccess;
        },
        @"post": ^(JSValue *packet) { post(handle, packet, *callback); },
        @"request": ^BOOL(NSNumber *key, NSString *url, NSString *method, NSDictionary *headers, JSValue *body) {
            NSURL *target = [NSURL URLWithString:url encodingInvalidCharacters:NO];
            if (!target || target.user || target.password) return NO;
            NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:target];
            request.HTTPMethod = method;
            request.allHTTPHeaderFields = headers;
            request.HTTPShouldHandleCookies = NO;
            if (!body.isNull) request.HTTPBody = [[body toString] dataUsingEncoding:NSUTF8StringEncoding];
            NSURLSessionDataTask *task = [session dataTaskWithRequest:request];
            task.taskDescription = key.stringValue;
            tasks[key.stringValue] = task;
            [task resume];
            return YES;
        },
        @"cancel": ^(NSNumber *key) {
            [tasks[key.stringValue] cancel];
            [tasks removeObjectForKey:key.stringValue];
        },
    };

    NSURL *resource = [NSBundle.mainBundle URLForResource:@"worker" withExtension:@"js"];
    NSString *script = resource ? [NSString stringWithContentsOfURL:resource encoding:NSUTF8StringEncoding error:nullptr] : nil;
    if (script) [context evaluateScript:script];
    JSValue *dispatch = context[@"macDispatch"];
    bool failed = !script || context.exception || !dispatch || dispatch.isUndefined;
    if (!failed) {
        @autoreleasepool {
            [dispatch callWithArguments:@[@{@"type": @"start", @"origin": text(address) ?: @"",
                                            @"password": (id)text(password) ?: NSNull.null}]];
            std::string{}.swap(password);
        }
        while (!stop && !context.exception && !sa_closing(handle)) {
            @autoreleasepool {
                SaPacket packet{};
                int status = sa_take(handle, &packet, 0);
                if (status < 0) break;
                NSArray *event = [transport nextEvent:status == 0];
                if (stop || sa_closing(handle)) break;
                [context[@"macTick"] callWithArguments:@[]];
                if (event && tasks[event[0]]) {
                    NSString *key = event[0];
                    NSString *kind = event[1];
                    NSMutableArray *arguments = [event mutableCopy];
                    arguments[0] = @(key.longLongValue);
                    if ([kind isEqualToString:@"data"]) {
                        JSValue *chunk = bytes(context, event[2]);
                        if (!chunk) { failed = true; break; }
                        arguments[2] = chunk;
                    } else if (event.count == 2) {
                        [tasks removeObjectForKey:key];
                    }
                    [context[@"macReceive"] callWithArguments:arguments];
                }
                if (status > 0) command(dispatch, packet);
            }
        }
        failed |= context.exception != nil;
        [dispatch callWithArguments:@[@{@"type": @"stop"}]];
    }
    [transport close];
    [session invalidateAndCancel];
    if (failed && !sa_closing(handle)) {
        constexpr char message[] = "The Mac service worker failed to run.";
        SaPacket error{};
        error.type = {"offline", 7};
        error.data = {message, sizeof(message) - 1};
        error.code = 500;
        sa_post(handle, &error);
    }
}

struct Connection final : MacConnection {
    std::atomic_bool stop{false};
    std::thread thread;
    Connection(void *handle, std::string address, std::string password, std::function<void(std::string)> remember)
        : thread([this](auto... args) {
            @autoreleasepool { run(stop, std::move(args)...); }
        }, handle, std::move(address), std::move(password), std::move(remember)) {}

    ~Connection() override {
        stop = true;
        thread.join();
    }
};
} // namespace

std::unique_ptr<MacConnection> connectMac(void *handle, std::string origin, std::string password,
                                          std::function<void(std::string)> remember) {
    return std::make_unique<Connection>(handle, std::move(origin), std::move(password), std::move(remember));
}
} // namespace office
