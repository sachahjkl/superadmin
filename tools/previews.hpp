#pragma once
#include "../native/scene.hpp"

namespace office {
struct Parts;
struct PreviewView { float yaw, pitch, roll=0; };
enum class PreviewStyle { Action, Model };
void renderPreview(Image &out,int index,const Parts &parts,PreviewView view,const Image &logo={},
                   PreviewStyle style=PreviewStyle::Action);
void renderToolIcon(Image &out,int index,Tool tool,const Image &logo);
Image previewAtlas(const Image &froment);
}
