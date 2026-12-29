#pragma once
#include "portal_view.hpp"
#include "program.hpp"

namespace office::research {

// A crop in the original eye's pixel grid. Both the grid and the texture start at the lower left.
struct PortalWindow {
    int columns,rows;
    int x,y,width,height;
    int left,bottom,right,top;

    PortalWindow(int w,int h) : columns(w),rows(h),x(0),y(0),width(w),height(h),
        left(0),bottom(0),right(w),top(h) {}
    PortalWindow(Rectangle ndc,int w,int h,Texture previous);
    Matrix projection(const View &view) const;
    void restrictDrawing() const;
};

struct PortalImage {
    Texture texture{};
    PortalWindow window{1,1};
};

class PortalDrawing {
    Program program;
public:
    PortalDrawing();
    void draw(const PortalWindow &screen,const View &view,const Opening &opening,Color colour,
              float time,const PortalImage *image=nullptr,bool preview=false);
};

} // namespace office::research
