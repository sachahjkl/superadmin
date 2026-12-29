#pragma once

#include "index.hpp"
#include <locale>
#include <sstream>
#include <unordered_set>

namespace office::menus {

struct FieldDraft {
    Edit edit;
    vector<string> selected, custom;
    bool supplied = false, acknowledged = false;
};

struct FormDraft {
    string id;
    uint64_t version = 0;
    vector<FieldDraft> fields;
    forms::Evaluation check;
    Document review = Document::None;
    size_t field = 0, choice = 0;
    bool dirty = true, copied = false;
    size_t top = 0, reviewedThrough = 0;

    void start(const Request &source) {
        *this = {};
        id = source.id;
        version = source.formVersion;
        if (!source.formUnavailable.empty()) return;
        for (const auto &field : source.fields) {
            FieldDraft value;
            value.supplied = !std::holds_alternative<std::monostate>(field.initial);
            if (const auto *choices = std::get_if<vector<string>>(&field.initial)) {
                string text;
                for (const auto &choice : *choices) {
                    if (forms::choiceValue(field, choice) || !field.custom) value.selected.push_back(choice);
                    else {
                        if (!value.custom.empty()) text += '\n';
                        value.custom.push_back(choice);
                        text += choice;
                    }
                }
                value.edit.set(std::move(text));
            } else if (const auto *text = std::get_if<string>(&field.initial)) value.edit.set(*text);
            else if (const auto *number = std::get_if<FormNumber>(&field.initial)) value.edit.set(forms::numberLabel(number->value));
            else if (const auto *boolean = std::get_if<bool>(&field.initial)) value.edit.set(*boolean ? "true" : "false");
            fields.push_back(std::move(value));
        }
    }

    void validate(const Request &source) {
        dirty = false;
        Json values = Json::object();
        for (size_t i = 0; i < fields.size(); ++i) {
            const auto &field = source.fields[i];
            const auto &value = fields[i];
            if (forms::external(field)) {
                if (value.acknowledged) values[field.key] = true;
            } else if (!value.supplied) continue;
            else if (forms::multiple(field)) {
                auto checked = value.selected;
                std::unordered_set<string_view> distinct(value.selected.begin(), value.selected.end());
                for (const auto &entry : value.custom) {
                    if (distinct.insert(entry).second) checked.push_back(entry);
                }
                values[field.key] = std::move(checked);
            } else if (field.type == "boolean") values[field.key] = value.edit.text == "true";
            else if (forms::numeric(field)) {
                const auto &text = value.edit.text;
                std::istringstream input(text);
                input.imbue(std::locale::classic());
                double number;
                // The Apple SDK only provides from_chars for integers. Reject silent underflow to zero.
                const bool nonzero = text.find_first_of("123456789") < text.find_first_of("eE");
                if (text.find_first_not_of("0123456789.eE+-") == string::npos &&
                    (input >> std::noskipws >> number) && input.eof() && std::isfinite(number) && (number != 0 || !nonzero))
                    values[field.key] = number;
                else values[field.key] = text;
            } else values[field.key] = value.edit.text;
        }
        auto updated = forms::evaluate(source.fields, values);
        if (updated.visible != check.visible) reviewedThrough = 0;
        check = std::move(updated);
    }
};

inline string fieldPrefix(const Request &request, size_t index) {
    return "field." + request.id + "." + std::to_string(request.formVersion) + "." + std::to_string(index) + ".";
}

// Copy and Hire child share their parent's inspector, but have their own editors.
struct InspectorDrafts {
    static constexpr size_t limit = 8;
    Binding owner;
    Edit prompt, title;
    string serverTitle;
    std::optional<string> editorTitle;
    string requestID;
    FormDraft form;
    vector<FormDraft> saved;
    uint64_t revision = 0;

    void bind(const Snapshot &snapshot, const Person &person) {
        if (owner.id != person.id || owner.directory != person.directory || !owner.connection(snapshot)) {
            *this = {};
            owner = Binding::capture(snapshot, person);
        }
        observeTitle(person.title);
    }

    void observeTitle(const string &value) {
        if (serverTitle == value) return;
        if (title.text == serverTitle) title.set(value);
        serverTitle = value;
    }

    void finishTitleEdit() {
        // Android can return the unchanged opening value after the field has followed a remote rename.
        if (editorTitle && title.text == *editorTitle) title.set(serverTitle);
        editorTitle.reset();
    }

    bool reconcile(const Snapshot &snapshot) {
        if (owner.id.empty()) return false;
        const auto *person = owner.connection(snapshot) ? snapshot.find(owner.id) : nullptr;
        if (!person || person->directory != owner.directory) {
            *this = {};
            return true;
        }
        if (revision && revision == snapshot.revision) return false;
        revision = snapshot.revision;
        observeTitle(person->title);
        const auto obsolete = [&](const FormDraft &draft) {
            const auto found = std::ranges::find(person->requests, draft.id, &Request::id);
            return found == person->requests.end() || found->permission || found->formVersion != draft.version;
        };
        std::erase_if(saved, obsolete);
        if (!form.version || !obsolete(form)) return false;
        form = {};
        return true;
    }

    void select(const Request &request) {
        requestID = request.id;
        if (form.id == request.id && form.version == request.formVersion) return;
        if (form.version && form.id != request.id) {
            form.review = Document::None;
            saved.push_back(std::move(form));
        }
        form = {};
        if (!request.permission) {
            const auto found = std::ranges::find(saved, request.id, &FormDraft::id);
            if (found != saved.end()) {
                if (found->version == request.formVersion) form = std::move(*found);
                saved.erase(found);
            }
            if (!form.version) form.start(request);
        }
        if (saved.size() + bool(form.version) > limit) saved.erase(saved.begin());
    }
};

} // namespace office::menus
