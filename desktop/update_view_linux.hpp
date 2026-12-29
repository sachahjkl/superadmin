#pragma once
#include "update_linux.hpp"
#include "text.hpp"
#include <cstdio>

namespace office {

struct UpdateNotice {
    double until=0;
    UpdateStage last=UpdateStage::Idle;

    void draw(const Type &type,double clock,bool touch,bool menuOpen) {
        const auto [stage,received,total]=linuxUpdateProgress();
        if (stage==UpdateStage::Idle || !total) return;
        const bool finished=stage==UpdateStage::Ready || stage==UpdateStage::Failed;
        if (stage!=last) {
            last=stage;
            until=clock+9;
        }
        if (finished && clock>=until) return;
        const float w=GetScreenWidth(),h=GetScreenHeight();
        const Color ink=stage==UpdateStage::Failed ? rgb(0xffad99) : rgb(0x9fe5c2);
        const string label=stage==UpdateStage::Downloading ? "Downloading update" :
                           stage==UpdateStage::Verifying ? "Verifying update" :
                           stage==UpdateStage::Installing ? "Installing update" :
                           stage==UpdateStage::Ready ? "Update ready. Restart to play it." :
                           "Update failed. Restart to retry.";
        char sizeText[64]{},percentText[8]{};
        if (!finished) {
            std::snprintf(sizeText,sizeof sizeText,"%.1f of %.1f MiB",double(received)/1048576,double(total)/1048576);
            std::snprintf(percentText,sizeof percentText,"%u%%",unsigned(received*100/total));
        }
        const string size=sizeText,percent=percentText;

        float u;
        Rectangle panel,bar;
        Vector2 title,amount,percentage;
        if (menuOpen) {
            // Match the canvas in menus::UI and keep the strip above its first row.
            const float menuScale=std::max(.1f,std::min(w/1280.f,h/720.f));
            const float menuTop=(h-660*menuScale)/2;
            if (menuTop<=0 || w<=0) return;
            constexpr float gap=12,barWidth=180;
            const float titleWidth=width(type.bold,label,18);
            const float sizeWidth=width(type.regular,size,16);
            const float progressWidth=finished ? 0 : 3*gap+barWidth+sizeWidth+width(type.bold,percent,16);
            const float panelWidth=2*gap+titleWidth+progressWidth;
            u=std::min({menuScale,menuTop/30,w/(panelWidth+8)});
            panel={(w-panelWidth*u)/2,menuTop-27*u,panelWidth*u,24*u};
            title={panel.x+gap*u,panel.y+3*u};
            bar={title.x+(titleWidth+gap)*u,panel.y+8.5f*u,barWidth*u,7*u};
            amount={bar.x+bar.width+gap*u,panel.y+4*u};
            percentage={amount.x+(sizeWidth+gap)*u,amount.y};
        } else {
            u=std::min(w/1080.f,h/660.f);
            const float right=touch ? 342 : 22;
            const float x=w-(right+356)*u,y=(touch ? 72 : 22)*u;
            panel={x,y,356*u,(finished ? 42 : 79)*u};
            title={x+13*u,y+10*u};
            bar={x+13*u,y+38*u,330*u,7*u};
            amount={x+13*u,y+52*u};
            percentage={x+290*u,amount.y};
        }
        DrawRectangleRec(panel,rgb(0x181b1f,230));
        write(type.bold,label,title.x,title.y,18*u,finished ? ink : WHITE);
        if (finished) return;
        DrawRectangleRec(bar,rgb(0x45494c));
        bar.width*=float(received)/float(total);
        DrawRectangleRec(bar,ink);
        write(type.regular,size,amount.x,amount.y,16*u,rgb(0xf0f0ec));
        write(type.bold,percent,percentage.x,percentage.y,16*u,ink);
    }
};

} // namespace office
