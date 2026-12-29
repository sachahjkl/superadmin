#pragma once
#include "core.hpp"
#include "../forks.hpp"

namespace office::menus {

// A comparison keeps its two IDs while the server reorders, archives or renames sessions.
struct Comparison {
    ForkView view;
    Binding source;
    struct Column {
        Binding binding;
        Edit draft;
        size_t top=0;
        bool inspected=false;
    };
    std::array<Column,2> columns;
    uint64_t serial=0;
    int writing=-1, creating=-1, asking=-1, picking=-1;
    bool details=false;
    string pending;

    bool connected(const Snapshot &s) const { return !view.source.empty() && source.connection(s); }

    void clear() {
        const auto previous=serial;
        *this={};
        serial=previous;
        view.revision=++serial;
    }
    bool idle() const { return writing<0 && creating<0 && asking<0 && picking<0; }
    void closeEditor() {
        details=false;
        writing=asking=picking=-1;
        for (auto &column:columns) column.draft={};
    }
    void select(int side,const string &id) {
        view.ids[side]=id;
        columns[side]={};
        view.revision=++serial;
    }
    void choose(const Snapshot &s,string id,string first={}) {
        clear();
        if (id.empty() || !s.online) return;
        const auto *original=s.find(id);
        source=original ? Binding::capture(s,*original) : Binding{id,s.serverKey,s.epoch,0};
        view.source=std::move(id);
        const auto it=s.forks.find(view.source);
        if (it==s.forks.end()) return;
        const auto &ids=it->second;
        if (ids.empty()) return;
        const auto *preferred=s.find(first);
        select(0,preferred && !preferred->archived && preferred->fork.source==view.source ? first : ids.front());
        if (ids.size()>1) select(1,ids[0]==view.ids[0] ? ids[1] : ids[0]);
    }

    bool alternatives(const Snapshot &s) const {
        const auto group=s.forks.find(view.source);
        if (group==s.forks.end()) return false;
        const size_t selected=size_t(view.member(s,0)!=nullptr)+size_t(view.member(s,1)!=nullptr);
        return group->second.size()>selected;
    }

    bool pick(const Snapshot &s,const string &id) {
        const auto *person=s.find(id);
        if (picking<0 || !connected(s) || !person || person->archived || person->fork.source!=view.source ||
            id==view.ids[0] || id==view.ids[1]) return false;
        select(std::exchange(picking,-1),id);
        return true;
    }

    void reload(const Snapshot &s) {
        if (!idle() || !connected(s)) return;
        if (const auto *original=s.find(view.source)) source=Binding::capture(s,*original);
        for (auto &column:columns) column.inspected=false;
    }

    bool ask(const Snapshot &s,int side) {
        const auto *original=source.validate(s);
        if (!idle() || !original || original->archived) return false;
        asking=side;
        return true;
    }
    std::optional<Command> create(const Snapshot &s) {
        const auto *original=source.validate(s);
        if (!original || original->archived || asking<0 || creating>=0 || writing>=0) return {};
        creating=std::exchange(asking,-1);
        pending=std::to_string(++serial);
        Command request=Command::forPerson("fork",s,*original,{},"compare");
        request.option=pending;
        return request;
    }
    bool confirm(const Snapshot &s,const Notice &notice) {
        if (creating<0 || !connected(s) || notice.epoch!=s.epoch || notice.source!=view.source ||
            notice.forkTag!=pending) return false;
        const int side=std::exchange(creating,-1);
        pending.clear();
        if (notice.error || notice.fork.empty() || notice.fork==view.source || notice.fork==view.ids[1-side])
            return false;
        // A notice can reach the game one frame before the corresponding snapshot.
        const auto *p=s.find(notice.fork);
        if (p && (p->archived || p->fork.source!=view.source)) return false;
        select(side,notice.fork);
        return true;
    }

    std::optional<Command> read(const Snapshot &s,int side) {
        const auto *p=view.member(s,side);
        auto &column=columns[side];
        if (!connected(s) || !p || column.inspected || writing==side) return {};
        column.binding=Binding::capture(s,*p);
        column.inspected=true;
        auto request=Command::forPerson("messages",s,*p,{},"compare");
        request.option=side ? "B" : "A";
        return request;
    }
    bool write(const Snapshot &s,int side) {
        const auto *p=view.member(s,side);
        if (!idle() || !connected(s) || !p) return false;
        writing=side;
        columns[side].binding=Binding::capture(s,*p);
        return true;
    }
    bool editable(const Snapshot &s) const {
        if (!connected(s) || writing<0) return false;
        const auto *p=view.member(s,writing);
        return p && p->id!=view.source && p==columns[writing].binding.validate(s);
    }
    std::optional<Command> submit(const Snapshot &s) {
        if (!editable(s)) return {};
        auto &column=columns[writing];
        if (blank(column.draft.text)) return {};
        auto request=Command::forPerson("queue",s,*view.member(s,writing),std::move(column.draft.text));
        column.top=0;
        closeEditor();
        return request;
    }
};

} // namespace office::menus
