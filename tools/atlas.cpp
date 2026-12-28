#include "actions.hpp"
#include <cstdio>
#include <string_view>

static bool save(office::Image atlas,const char *path) {
    Image image{atlas.rgba.data(),atlas.width,atlas.height,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    if (ExportImage(image,path)) return true;
    std::fprintf(stderr,"Cannot write PNG: %s\n",path);
    return false;
}

int main(int argc,char **argv) {
    if (argc!=4) {
        std::fprintf(stderr,"Usage: atlas <print-logo.png> <models.png> <actions.png>\n");
        return 2;
    }
    for (int i=1;i<argc;++i) {
        if (!IsFileExtension(argv[i],".png")) {
            std::fprintf(stderr,"Expected a PNG path: %s\n",argv[i]);
            return 2;
        }
        for (int j=1;j<i;++j) if (std::string_view(argv[i])==argv[j]) {
            std::fprintf(stderr,"Duplicate atlas path: %s\n",argv[i]);
            return 2;
        }
    }

    SetTraceLogLevel(LOG_NONE);
    Image input=LoadImage(argv[1]);
    if (!input.data) {
        std::fprintf(stderr,"Cannot load logo: %s\n",argv[1]);
        return 1;
    }
    ImageFormat(&input,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    const auto *bytes=static_cast<unsigned char *>(input.data);
    office::Image logo{input.width,input.height,{bytes,bytes+size_t(input.width)*input.height*4}};
    UnloadImage(input);
    return save(office::previewAtlas(logo),argv[2]) && save(office::actionAtlas(logo),argv[3]) ? 0 : 1;
}
