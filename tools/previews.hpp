#pragma once
#include "../native/office.hpp"

namespace office {
struct Parts;
struct PreviewView { float yaw, pitch, roll=0; };
void renderPreview(Image &out,int index,const Parts &parts,PreviewView view,const Image &logo={});
Image previewAtlas(const Image &froment);
}
