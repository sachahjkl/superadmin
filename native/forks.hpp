#pragma once
#include "office.hpp"

#include <utility>

namespace office {

struct ForkView {
    string source;
    std::array<string,2> ids;
    uint64_t revision=0;

    const Person *member(const Snapshot &snapshot,int side) const {
        const auto *p=snapshot.find(ids[side]);
        return p && !p->archived && !source.empty() && p->fork.source==source ? p : nullptr;
    }
};

inline const char *replyState(const Person &p) {
    if (p.duty==Duty::Interrupted) return "Interrupted";
    if (p.duty==Duty::Failed) return "Failed";
    if (p.needsYou()) return "Needs you";
    if (p.running) return "Working";
    if (p.queuedInstruction) return "Queued";
    if (!p.answer) return "No reply loaded";
    if (!p.answer->text.empty()) return "Answered";
    return p.answer->prompt.empty() ? "Ready" : "No reply";
}

} // namespace office
