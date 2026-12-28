#include "../tools/actions.hpp"
#include <cstdio>

static bool check(const office::Image &atlas,const char *name,int rows,int count) {
    if (atlas.width!=6*256 || atlas.height!=rows*256 ||
        atlas.rgba.size()!=size_t(atlas.width)*atlas.height*4) {
        std::fprintf(stderr,"Invalid %s atlas dimensions\n",name);
        return false;
    }
    for (int cell=0;cell<rows*6;++cell) {
        int visible=0,partial=0;
        for (int y=0;y<256;++y) for (int x=0;x<256;++x) {
            const int u=cell%6*256+x,v=cell/6*256+y;
            const auto alpha=atlas.rgba[4*(v*atlas.width+u)+3];
            if (alpha && (cell>=count || x<3 || y<3 || x>=253 || y>=253)) {
                std::fprintf(stderr,"Unexpected %s pixel in cell %d at %d,%d\n",name,cell,x,y);
                return false;
            }
            visible+=alpha>=128;
            partial+=alpha>0 && alpha<255;
        }
        if (cell<count && (visible<2000 || partial<100)) {
            std::fprintf(stderr,"Incomplete %s cell %d: %d visible, %d partial\n",name,cell,visible,partial);
            return false;
        }
    }
    return true;
}

static bool outlined(const office::Image &atlas,int cell) {
    const auto pixel=[&](int x,int y) {
        const int u=cell%6*256+x,v=cell/6*256+y;
        return &atlas.rgba[4*(v*atlas.width+u)];
    };
    // A black backdrop must reveal the inner rim, and a white one the outer rim.
    int rows=0,shadow=0;
    for (int y=0;y<256;++y) {
        for (int x=0;x<245;++x) {
            const auto *edge=pixel(x,y);
            if (edge[3]<245) continue;
            const auto *inner=pixel(x+7,y);
            if (edge[0]<50 && inner[0]>210 && inner[3]>=245) ++rows;
            break;
        }
    }
    for (int x=0;x<256;++x) {
        for (int y=255;y>0;--y) {
            const auto *p=pixel(x,y);
            if (p[3]<25) continue;
            if (p[3]<200 && p[0]<50) ++shadow;
            break;
        }
    }
    if (rows>=12 && shadow>=32) return true;
    std::fprintf(stderr,"Missing contrast on action %d: %d rim rows, %d shadow columns\n",cell,rows,shadow);
    return false;
}

int main() {
    static_assert(int(office::Tool::Baton)==6 && int(office::Tool::Count)==9);
    static_assert(int(office::Icon::Camera)==36 && int(office::Icon::Count)==40);
    if (office::propNames().size()!=22) return 1;
    const auto actions=office::actionAtlas({});
    const int count=int(office::Icon::Count);
    if (!check(office::previewAtlas({}),"model",5,30) || !check(actions,"action",7,count)) return 1;
    for (int i=0;i<count;++i) if (!outlined(actions,i)) return 1;
    return 0;
}
