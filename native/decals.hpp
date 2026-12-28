#pragma once

namespace office::glsl {

constexpr auto decalVertex = R"GLSL(#version 330
in vec3 vertexPosition;
uniform mat4 boxToClip;
void main() {
    gl_Position=boxToClip*vec4(vertexPosition,1.);
}
)GLSL";

constexpr auto decalFragment = R"GLSL(#version 330
uniform sampler2D depthImage;
uniform sampler2D atlas;
uniform mat4 clipToBox;
uniform vec3 tile;
out vec4 finalColor;
void main() {
    float depth=texelFetch(depthImage,ivec2(gl_FragCoord.xy),0).r;
    if (depth>=1.) discard;
    vec2 uv=gl_FragCoord.xy/vec2(textureSize(depthImage,0));
    vec4 point=clipToBox*vec4(vec3(uv,depth)*2.-1.,1.);
    if (any(greaterThan(abs(point.xyz),vec3(point.w)))) discard;
    vec2 local=point.xy/point.w*vec2(.5,-.5)+.5;
    vec2 pixel=vec2(tile.x,0.)+.5+local*(vec2(tile.y,float(textureSize(atlas,0).y))-1.);
    finalColor=textureLod(atlas,pixel/vec2(textureSize(atlas,0)),0.);
    finalColor.a*=tile.z;
}
)GLSL";

} // namespace office::glsl
