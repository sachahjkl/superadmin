#pragma once

#include "office.hpp"

#include <charconv>
#include <cmath>
#include <limits>
#include <nlohmann/json.hpp>

namespace office::forms {

using Json = nlohmann::json;

inline constexpr size_t maxFields = 32, maxOptions = 64, maxConditions = 16, maxInput = 16000;

inline bool alpha(char ch) { return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z'); }
inline bool digit(char ch) { return ch >= '0' && ch <= '9'; }
inline char lower(char ch) { return ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch; }

inline string identifier(string_view text) {
    string result;
    for (char ch : text) if (alpha(ch) || digit(ch)) result += lower(ch);
    return result;
}

inline bool credentialName(string_view text) {
    const auto key = identifier(text);
    constexpr string_view names[] = {"password", "passwd", "passphrase", "secret", "token", "authorization",
        "cookie", "credential", "credentials", "apikey", "clientsecret", "accesstoken", "refreshtoken",
        "idtoken", "privatekey", "sshkey", "bearertoken", "securitycode", "onetimepassword", "otp"};
    return std::ranges::find(names, key) != std::end(names) || key.ends_with("password") ||
        key.ends_with("secret") || key.ends_with("token") || key.ends_with("apikey") || key.ends_with("privatekey");
}

inline int hex(char ch) {
    if (digit(ch)) return ch - '0';
    ch = lower(ch);
    return ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : -1;
}

inline bool credentialURL(string_view url) {
    const auto scheme = url.find(':');
    if (scheme != string_view::npos) {
        auto address = url.substr(scheme + 1);
        if (address.starts_with('/') || address.starts_with('\\')) {
            const auto first = address.find_first_not_of("/\\");
            if (first != string_view::npos) {
                address.remove_prefix(first);
                if (address.substr(0, address.find_first_of("/?#\\")).find('@') != string_view::npos) return true;
            }
        }
    }
    const auto start = url.find_first_of("?#");
    if (start == string_view::npos) return false;
    url.remove_prefix(start + 1);
    while (!url.empty()) {
        const auto end = url.find_first_of("&#;");
        const auto part = url.substr(0, end);
        const auto sep = part.find('=');
        if (sep != string_view::npos) {
            string key;
            for (size_t i = 0; i < sep; ++i) {
                if (part[i] == '%' && i + 2 < sep && hex(part[i + 1]) >= 0 && hex(part[i + 2]) >= 0) {
                    key += char(hex(part[i + 1]) * 16 + hex(part[i + 2]));
                    i += 2;
                } else key += part[i];
            }
            const auto name = identifier(key);
            if (credentialName(key) || name == "signature" || name == "sig" || name == "code" ||
                name == "xamzsignature" || name == "xamzcredential") return true;
        }
        if (end == string_view::npos) break;
        url.remove_prefix(end + 1);
    }
    return false;
}

inline size_t utf8Length(string_view text, size_t at) {
    const unsigned char first = text[at];
    if (first < 0x80) return 1;
    if (first < 0xc2 || first > 0xf4) return 0;
    const size_t count = first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
    if (text.size() - at < count) return 0;
    const unsigned char second = text[at + 1];
    if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second >= 0xa0) ||
        (first == 0xf0 && second < 0x90) || (first == 0xf4 && second >= 0x90)) return 0;
    for (size_t i = 1; i < count; ++i) {
        if ((static_cast<unsigned char>(text[at + i]) & 0xc0) != 0x80) return 0;
    }
    return count;
}

inline std::optional<size_t> utf16Length(string_view text) {
    size_t units = 0;
    for (size_t at = 0; at < text.size();) {
        const auto count = utf8Length(text, at);
        if (!count) return {};
        units += count == 4 ? 2 : 1;
        at += count;
    }
    return units;
}

inline FormValue value(const Json &input) {
    if (input.is_string()) return input.get<string>();
    if (input.is_boolean()) return input.get<bool>();
    if (input.is_number()) return FormNumber{input.get<double>()};
    if (input.is_array() && std::ranges::all_of(input, [](const Json &entry) { return entry.is_string(); }))
        return input.get<vector<string>>();
    return {};
}

inline Json json(const FormValue &input) {
    return std::visit([](const auto &value) -> Json {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, std::monostate>) return nullptr;
        else if constexpr (std::is_same_v<T, FormNumber>) return value.value;
        else return value;
    }, input);
}

inline bool multiple(const Field &field) { return field.type == "multiselect"; }
inline bool external(const Field &field) { return field.type == "external"; }
inline bool numeric(const Field &field) { return field.type == "integer" || field.type == "number"; }

inline bool choiceValue(const Field &field, string_view value) {
    return std::ranges::any_of(field.choices, [value](const Choice &choice) { return choice.value == value; });
}

inline bool concealed(const Field &field) {
    return field.hidden || credentialName(field.type) || credentialName(field.key) || credentialName(field.title);
}

inline string label(const Field &field) { return field.title.empty() ? field.key : field.title; }

inline std::optional<unsigned> unsignedNumber(string_view text) {
    if (text.empty()) return {};
    unsigned number = 0;
    const auto end = text.data() + text.size();
    const auto read = std::from_chars(text.data(), end, number);
    if (read.ec != std::errc{} || read.ptr != end) return {};
    return number;
}

inline bool ipv4(string_view host) {
    for (int i = 0; i < 4; ++i) {
        const size_t dot = host.find('.');
        if ((dot == string_view::npos) != (i == 3)) return false;
        const auto chunk = host.substr(0, dot);
        const auto number = unsignedNumber(chunk);
        if (!number || *number > 255 || (chunk.size() > 1 && chunk.front() == '0')) return false;
        if (i < 3) host.remove_prefix(dot + 1);
    }
    return true;
}

inline std::optional<int> ipv6Groups(string_view part, bool last) {
    if (part.empty()) return 0;
    int groups = 0;
    for (;;) {
        const size_t colon = part.find(':');
        const auto group = part.substr(0, colon);
        if (group.find('.') != string_view::npos) {
            if (!last || colon != string_view::npos || !ipv4(group)) return {};
            return groups + 2;
        }
        if (group.empty() || group.size() > 4 || !std::ranges::all_of(group, [](char ch) { return hex(ch) >= 0; })) return {};
        ++groups;
        if (colon == string_view::npos) return groups;
        part.remove_prefix(colon + 1);
    }
}

inline bool ipv6(string_view host) {
    const size_t skip = host.find("::");
    if (skip == string_view::npos) return ipv6Groups(host, true) == 8;
    const auto left = ipv6Groups(host.substr(0, skip), false);
    const auto right = ipv6Groups(host.substr(skip + 2), true);
    return left && right && *left + *right < 8;
}

inline bool domain(string_view host) {
    if (host.ends_with('.')) host.remove_suffix(1);
    if (host.empty() || host.size() > 253) return false;
    const auto last = host.substr(host.find_last_of('.') + 1);
    if (std::ranges::all_of(last, digit) || (last.size() > 2 && last[0] == '0' && lower(last[1]) == 'x' &&
        std::ranges::all_of(last.substr(2), [](char ch) { return hex(ch) >= 0; }))) return ipv4(host);
    for (;;) {
        const auto dot = host.find('.');
        const auto part = host.substr(0, dot);
        if (part.empty() || part.size() > 63 || part.front() == '-' || part.back() == '-' ||
            !std::ranges::all_of(part, [](char ch) { return alpha(ch) || digit(ch) || ch == '-'; })) return false;
        if (dot == string_view::npos) return true;
        host.remove_prefix(dot + 1);
    }
}

inline bool uriCharacters(string_view uri) {
    for (size_t i = 0; i < uri.size(); ++i) {
        const char ch = uri[i];
        if (ch == '%') {
            if (uri.size() - i < 3 || hex(uri[i + 1]) < 0 || hex(uri[i + 2]) < 0) return false;
            i += 2;
        } else if (!alpha(ch) && !digit(ch) && string_view("-._~:/?#[]@!$&'()*+,;=").find(ch) == string_view::npos) {
            return false;
        }
    }
    return true;
}

inline bool httpURL(string_view url) {
    const size_t colon = url.find(':');
    if (colon == string_view::npos || colon < 4 || colon > 5 || !uriCharacters(url) || credentialURL(url)) return false;
    string scheme(url.substr(0, colon));
    std::ranges::transform(scheme, scheme.begin(), lower);
    if ((scheme != "http" && scheme != "https") || !url.substr(colon + 1).starts_with("//")) return false;
    const auto rest = url.substr(colon + 3);
    const auto authority = rest.substr(0, rest.find_first_of("/?#"));
    size_t port;
    if (authority.starts_with('[')) {
        const size_t end = authority.find(']');
        if (end == string_view::npos || !ipv6(authority.substr(1, end - 1))) return false;
        if (end + 1 == authority.size()) return true;
        port = end + 1;
        if (authority[port] != ':') return false;
    } else {
        port = authority.find(':');
        if (!domain(authority.substr(0, port))) return false;
        if (port == string_view::npos) return true;
    }
    const auto number = unsignedNumber(authority.substr(port + 1));
    return number && *number <= 65535;
}

inline bool uri(string_view text) {
    const size_t colon = text.find(':');
    if (colon == string_view::npos || !colon || !alpha(text.front()) || !uriCharacters(text) || credentialURL(text)) return false;
    const auto scheme = text.substr(0, colon);
    if (!std::ranges::all_of(scheme, [](char ch) { return alpha(ch) || digit(ch) || ch == '+' || ch == '-' || ch == '.'; }))
        return false;
    string folded(scheme);
    std::ranges::transform(folded, folded.begin(), lower);
    return folded == "http" || folded == "https" ? httpURL(text) : colon + 1 < text.size();
}

inline string visibleURL(string_view url) {
    string text;
    for (unsigned char ch : url) {
        if (ch >= 33 && ch <= 126 && ch != '\\') text += char(ch);
        else {
            constexpr char digits[] = "0123456789ABCDEF";
            text += "\\x";
            text += digits[ch >> 4];
            text += digits[ch & 15];
        }
    }
    return text;
}

inline bool date(string_view input) {
    if (input.size() != 10 || input[4] != '-' || input[7] != '-') return false;
    const auto year = unsignedNumber(input.substr(0, 4));
    const auto month = unsignedNumber(input.substr(5, 2));
    const auto day = unsignedNumber(input.substr(8, 2));
    if (!year || !month || !day || !*month || *month > 12 || !*day) return false;
    constexpr int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = *year % 4 == 0 && (*year % 100 != 0 || *year % 400 == 0);
    return *day <= unsigned(days[*month - 1] + (*month == 2 && leap));
}

inline bool dateTime(string_view input) {
    if (input.size() < 17 || !date(input.substr(0, 10)) || (input[10] != 'T' && input[10] != 't') || input[13] != ':')
        return false;
    const auto hour = unsignedNumber(input.substr(11, 2));
    const auto minute = unsignedNumber(input.substr(14, 2));
    if (!hour || !minute || *hour > 23 || *minute > 59) return false;
    size_t at = 16;
    if (input[at] == ':') {
        if (input.size() - at < 3) return false;
        const auto second = unsignedNumber(input.substr(at + 1, 2));
        if (!second || *second > 59) return false;
        at += 3;
        if (at < input.size() && input[at] == '.') {
            const size_t first = ++at;
            while (at < input.size() && digit(input[at])) ++at;
            if (at == first) return false;
        }
    }
    const auto zone = input.substr(at);
    if (zone == "Z" || zone == "z") return true;
    if (zone.size() != 6 || (zone[0] != '+' && zone[0] != '-') || zone[3] != ':') return false;
    const auto hours = unsignedNumber(zone.substr(1, 2));
    const auto minutes = unsignedNumber(zone.substr(4, 2));
    return hours && minutes && *hours <= 23 && *minutes <= 59;
}

inline bool email(string_view input) {
    const size_t at = input.find('@');
    if (!at || at == string_view::npos || input.find('@', at + 1) != string_view::npos ||
        std::ranges::any_of(input, [](unsigned char ch) { return ch <= 32 || ch == 127; })) return false;
    const auto host = input.substr(at + 1);
    const size_t dot = host.rfind('.');
    return dot != string_view::npos && dot != 0 && dot + 1 < host.size();
}

inline bool matches(const Condition &rule, const Json &answers) {
    const auto actual = answers.find(rule.key);
    if (actual == answers.end()) return false;
    const Json expected = json(rule.value);
    const bool equal = actual->is_array() ?
        std::ranges::any_of(*actual, [&](const Json &item) { return item == expected; }) : *actual == expected;
    return rule.op == "eq" ? equal : rule.op == "neq" && !equal;
}

inline string numberLabel(double number) {
    if (std::isinf(number)) return number < 0 ? "-Infinity" : "Infinity";
    if (std::isnan(number)) return "NaN";
    return Json(number).dump();
}

inline string validateValue(const Field &field, const Json &answer) {
    if (answer.is_null()) return field.required || external(field) ? "an answer is required." : "";
    if (external(field)) {
        if (!httpURL(field.url)) return "review this destination in Tower.";
        return answer == Json(true) ? "" : "review and acknowledge the external destination.";
    }
    if (field.type == "string") {
        if (!answer.is_string()) return "enter text.";
        const auto &text = answer.get_ref<const string &>();
        const auto length = utf16Length(text);
        if (!length || text.find('\0') != string::npos) return "enter valid text.";
        if (field.required && !*length) return "an answer is required.";
        if (field.minLength && *length < *field.minLength) return "enter at least " + std::to_string(*field.minLength) + " UTF-16 units.";
        if (field.maxLength && *length > *field.maxLength) return "enter at most " + std::to_string(*field.maxLength) + " UTF-16 units.";
        if (field.format == "email" && !email(text)) return "enter an email address.";
        if (field.format == "uri" && !uri(text)) return "enter an absolute URI without credentials.";
        if (field.format == "date" && !date(text)) return "enter a date as YYYY-MM-DD.";
        if (field.format == "date-time" && !dateTime(text)) return "enter an ISO date and time with a time zone.";
        if (field.hasChoices && !field.custom && !choiceValue(field, text)) return "select an available option.";
        return {};
    }
    if (numeric(field)) {
        const auto number = answer.is_number() ? answer.get<double>() : std::numeric_limits<double>::quiet_NaN();
        if (!std::isfinite(number)) return "enter a finite number.";
        if (field.type == "integer" && std::trunc(number) != number) return "enter a whole number.";
        if (field.minimum && number < *field.minimum) return "enter a number at least " + numberLabel(*field.minimum) + ".";
        if (field.maximum && number > *field.maximum) return "enter a number at most " + numberLabel(*field.maximum) + ".";
        return {};
    }
    if (field.type == "boolean") return answer.is_boolean() ? "" : "choose Yes or No.";
    if (multiple(field)) {
        if (!answer.is_array() || !std::ranges::all_of(answer, [](const Json &item) { return item.is_string(); }))
            return "select text options.";
        if (field.required && answer.empty()) return "select at least one option.";
        if (field.minItems && answer.size() < *field.minItems) return "select at least " + std::to_string(*field.minItems) + " options.";
        if (field.maxItems && answer.size() > *field.maxItems) return "select at most " + std::to_string(*field.maxItems) + " options.";
        if (!field.custom && !std::ranges::all_of(answer, [&](const Json &item) {
            return choiceValue(field, item.get_ref<const string &>());
        })) return "select only the available options.";
        return {};
    }
    return "answer this field in Tower.";
}

inline string schemaProblem(const vector<Field> &fields) {
    if (fields.empty() || fields.size() > maxFields) return "This form is outside the inspector size limit.";
    std::unordered_map<string, const Field *> earlier;
    size_t bytes = 0;
    const auto budget = [&](string_view text) {
        bytes += text.size();
        return text.size() <= maxInput && bytes <= 8 * maxInput;
    };
    for (const auto &field : fields) {
        if (concealed(field) || (external(field) && credentialURL(field.url))) return "Review this private form in Tower.";
        if (field.type != "string" && field.type != "boolean" && !numeric(field) && !external(field) && !multiple(field))
            return "This form has an unsupported field type. Review it in Tower.";
        if (field.key.empty() || field.key.size() > 256 || field.key.find('\0') != string::npos ||
            field.choices.size() > maxOptions || field.conditions.size() > maxConditions ||
            !budget(field.title) || !budget(field.description) || !budget(field.placeholder) || !budget(field.url) ||
            (field.pattern && !budget(*field.pattern)))
            return "This form is outside the inspector size limit.";
        if (const auto *text = std::get_if<string>(&field.initial); text && !budget(*text))
            return "This form is outside the inspector size limit.";
        if (const auto *items = std::get_if<vector<string>>(&field.initial);
            items && (items->size() > maxOptions || !std::ranges::all_of(*items, budget)))
            return "This form is outside the inspector size limit.";
        for (const auto &choice : field.choices) {
            if (!budget(choice.value) || !budget(choice.label) || !budget(choice.description))
                return "This form is outside the inspector size limit.";
        }
        if (!field.format.empty() && field.format != "email" && field.format != "uri" &&
            field.format != "date" && field.format != "date-time")
            return "This form has an unsupported format. Review it in Tower.";
        if ((field.minimum && std::isnan(*field.minimum)) || (field.maximum && std::isnan(*field.maximum)))
            return "This form has an invalid number bound. Review it in Tower.";
        for (const auto &rule : field.conditions) {
            const auto previous = earlier.find(rule.key);
            if (previous == earlier.end() || external(*previous->second) || (rule.op != "eq" && rule.op != "neq"))
                return "This form has an unsupported condition. Review it in Tower.";
            const auto &prior = *previous->second;
            if (const auto *text = std::get_if<string>(&rule.value); text && !budget(*text))
                return "This form is outside the inspector size limit.";
            const bool compatible = numeric(prior) ? std::holds_alternative<FormNumber>(rule.value) :
                prior.type == "boolean" ? std::holds_alternative<bool>(rule.value) : std::holds_alternative<string>(rule.value);
            if (!compatible) return "This form has an invalid condition operand. Review it in Tower.";
        }
        if (!earlier.emplace(field.key, &field).second) return "This form has duplicate keys. Review it in Tower.";
    }
    return {};
}

struct Evaluation {
    Json answer = Json::object();
    vector<bool> visible;
    string problem;
};

inline Evaluation evaluate(const vector<Field> &fields, const Json &values, bool strict = false) {
    Evaluation result;
    result.visible.reserve(fields.size());
    if (!values.is_object()) {
        result.problem = "Enter a form answer object.";
        return result;
    }
    for (const auto &field : fields) {
        // Only validated answers from already visible fields can unlock another field.
        const bool active = !concealed(field) && std::ranges::all_of(field.conditions, [&](const Condition &rule) {
            return matches(rule, result.answer);
        });
        result.visible.push_back(active);
        const auto proposed = values.find(field.key);
        if (!active) {
            if (strict && proposed != values.end() && result.problem.empty())
                result.problem = "Remove answers for concealed fields and review the form again.";
            continue;
        }
        const Json empty;
        const auto &answer = proposed == values.end() ? empty : *proposed;
        const string issue = proposed != values.end() && answer.is_null() ? "enter a value or leave it unanswered." : validateValue(field, answer);
        if (result.problem.empty() && !issue.empty()) result.problem = label(field) + ": " + issue;
        if (issue.empty() && !answer.is_null()) result.answer[field.key] = answer;
    }
    if (strict && result.problem.empty() && values.size() != result.answer.size())
        result.problem = "Remove unknown fields and review the form again.";
    return result;
}

inline string constraints(const Field &field) {
    string text;
    const auto append = [&](const string &item) {
        if (!text.empty()) text += '\n';
        text += item;
    };
    if (field.minimum) append("Minimum: " + numberLabel(*field.minimum));
    if (field.maximum) append("Maximum: " + numberLabel(*field.maximum));
    if (field.minLength) append("Minimum length (UTF-16 units): " + std::to_string(*field.minLength));
    if (field.maxLength) append("Maximum length (UTF-16 units): " + std::to_string(*field.maxLength));
    if (field.minItems) append("Minimum selections: " + std::to_string(*field.minItems));
    if (field.maxItems) append("Maximum selections: " + std::to_string(*field.maxItems));
    if (!field.format.empty()) append("Format: " + field.format);
    return text;
}

} // namespace office::forms
