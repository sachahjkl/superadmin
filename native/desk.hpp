#pragma once
#include <array>
#include <algorithm>

namespace office {

struct Desk {
    static constexpr int count=15, travel=6, rise=10;
    struct Mount {
        int feed=0, x=0, y=0, extension=0;
        constexpr bool operator==(const Mount &) const = default;
    };
    std::array<Mount,count> mounts{};
    int height=0;
    constexpr Desk() {
        for (int i=0;i<count;++i) mounts[i].feed=i;
    }
    constexpr bool operator==(const Desk &) const = default;
    bool valid() const {
        std::array<bool,count> used{};
        int extended=0;
        for (auto m:mounts) {
            if (m.feed<0 || m.feed>=count || used[m.feed] || m.x < -2 || m.x>2 ||
                m.y < -2 || m.y>2 || m.extension<0 || m.extension>travel) return false;
            used[m.feed]=true;
            extended+=m.extension>0;
        }
        return extended<=1 && height>=0 && height<=rise;
    }
    void adjust(int slot,int dx,int dy,int depth) {
        auto &m=mounts[slot];
        m.x=std::clamp(m.x+dx,-2,2);
        m.y=std::clamp(m.y+dy,-2,2);
        if (depth>0) for (auto &other:mounts) if (&other!=&m) other.extension=0;
        m.extension=std::clamp(m.extension+depth,0,travel);
    }
};

} // namespace office
