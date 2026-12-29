#pragma once
#include "office.hpp"
#include "desk.hpp"

namespace office {

// A directory update can move an employee between screens during a tap.
class CommandWall {
public:
    static constexpr int size=Desk::count;
    struct Screen {
        string id;
        int assignment=0;
        int64_t run=0;
    };

    void update(const Snapshot &state,int turn=0,const Desk &desk={}) {
        const bool changed=epoch!=state.epoch || server!=state.serverKey || online!=state.online;
        if (changed) {
            epoch=state.epoch;
            server=state.serverKey;
            online=state.online;
            page=0;
        }
        pages=online ? std::max(1,int((state.order.size()+size-1)/size)) : 1;
        page=(std::min(page,pages-1)+turn+pages)%pages;
        for (int i=0;i<size;++i) {
            const size_t index=page*size+desk.mounts[i].feed;
            auto &screen=screens[i];
            const auto *person=online && index<state.order.size() ? state.find(state.order[index]) : nullptr;
            const string_view id=person ? string_view(person->id) : string_view{};
            const int64_t run=person ? person->run : 0;
            if (!changed && screen.id==id && screen.run==run) continue;
            screen.id=id;
            screen.run=run;
            screen.assignment=next;
            next=next==0x7fffffff ? 1 : next+1;
        }
    }

    const Screen &operator[](int slot) const { return screens[slot]; }
    const Person *subject(const Snapshot &state,int slot,int painted) const {
        if (slot<0 || slot>=size || !online || !state.online || state.epoch!=epoch || state.serverKey!=server)
            return nullptr;
        const auto &screen=screens[slot];
        if (painted!=screen.assignment || screen.id.empty()) return nullptr;
        const auto *person=state.find(screen.id);
        return person && person->run==screen.run ? person : nullptr;
    }
    int number() const { return page+1; }
    int count() const { return pages; }
    string pageLabel() const { return "Page "+std::to_string(number())+" of "+std::to_string(pages); }
private:
    std::array<Screen,size> screens{};
    int page=0, pages=1, next=1;
    int64_t epoch=0;
    string server;
    bool online=false;
};

} // namespace office
