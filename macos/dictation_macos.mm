#import <AVFoundation/AVFoundation.h>
#import <Speech/Speech.h>

#include "../native/menus/dictation.hpp"

namespace office::menus {
namespace {
using namespace std::chrono;

// The system can finish a permission prompt after the menu has closed.
// Callbacks retain only their own result, never the menu or its worker.
bool waitFor(dispatch_semaphore_t event, Recording &job, seconds timeout, bool recording = false) {
    auto deadline = steady_clock::now() + timeout;
    while (!job.cancelled && !(recording && job.stop) && steady_clock::now() < deadline) {
        if (!dispatch_semaphore_wait(event, dispatch_time(DISPATCH_TIME_NOW, 25 * NSEC_PER_MSEC))) return true;
    }
    return false;
}

bool authorized(Recording &job) {
    if ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio] == AVAuthorizationStatusNotDetermined) {
        auto event = dispatch_semaphore_create(0);
        [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL) {
            dispatch_semaphore_signal(event);
        }];
        if (!waitFor(event, job, seconds(60))) return false;
    }
    if (job.cancelled || [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio] != AVAuthorizationStatusAuthorized)
        return false;
    if ([SFSpeechRecognizer authorizationStatus] == SFSpeechRecognizerAuthorizationStatusNotDetermined) {
        auto event = dispatch_semaphore_create(0);
        [SFSpeechRecognizer requestAuthorization:^(SFSpeechRecognizerAuthorizationStatus) {
            dispatch_semaphore_signal(event);
        }];
        if (!waitFor(event, job, seconds(60))) return false;
    }
    return !job.cancelled && [SFSpeechRecognizer authorizationStatus] == SFSpeechRecognizerAuthorizationStatusAuthorized;
}
} // namespace

const char *transcribe(Recording &job) {
    @autoreleasepool {
        if (!authorized(job)) return "Allow microphone and speech access in System Settings.";
        SFSpeechRecognizer *recognizer = [[SFSpeechRecognizer alloc] initWithLocale:NSLocale.currentLocale];
        if (!recognizer.supportsOnDeviceRecognition || !recognizer.available)
            return "On-device speech recognition is unavailable for this language.";
        AVAudioEngine *engine = [AVAudioEngine new];
        AVAudioInputNode *input = engine.inputNode;
        AVAudioFormat *format = [input outputFormatForBus:0];
        if (!format.channelCount || !format.sampleRate || job.cancelled) return "No microphone available.";

        SFSpeechAudioBufferRecognitionRequest *request = [SFSpeechAudioBufferRecognitionRequest new];
        request.requiresOnDeviceRecognition = YES;
        request.shouldReportPartialResults = NO;
        auto event = dispatch_semaphore_create(0);
        __block NSString *text = nil;
        SFSpeechRecognitionTask *task = [recognizer recognitionTaskWithRequest:request
            resultHandler:^(SFSpeechRecognitionResult *result, NSError *error) {
                if ([result isFinal] || error) {
                    if ([result isFinal]) text = result.bestTranscription.formattedString;
                    dispatch_semaphore_signal(event);
                }
            }];
        if (!task) return "Cannot start speech recognition.";
        bool finished = false;
        bool tapped = false;
        @try {
            [input installTapOnBus:0 bufferSize:1024 format:format
                block:^(AVAudioPCMBuffer *buffer, AVAudioTime *) {
                    [request appendAudioPCMBuffer:buffer];
                }];
            tapped = true;
            if (job.cancelled || ![engine startAndReturnError:nullptr]) return "Cannot start the microphone.";
            job.phase = Recording::Listening;
            finished = waitFor(event, job, seconds(60), true);
            job.phase = Recording::Transcribing;
        } @catch (NSException *) {
            return "Check the microphone in System Settings.";
        } @finally {
            [engine stop];
            if (tapped) [input removeTapOnBus:0];
            [request endAudio];
            if (job.cancelled || job.phase == Recording::Starting) [task cancel];
        }
        if (!finished && !waitFor(event, job, seconds(20))) {
            [task cancel];
            return "Speech recognition timed out.";
        }
        if (!text || text.length > 16000) return "No usable speech detected.";
        job.text = text.UTF8String;
        return nullptr;
    }
}
} // namespace office::menus
