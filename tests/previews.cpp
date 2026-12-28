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

int main() {
    static_assert(int(office::Tool::Count)==7);
    static_assert(int(office::Icon::Camera)==36 && int(office::Icon::Count)==37);
    if (office::propNames().size()!=22) return 1;
    return check(office::previewAtlas({}),"model",5,28) &&
           check(office::actionAtlas(),"action",7,37) ? 0 : 1;
}
