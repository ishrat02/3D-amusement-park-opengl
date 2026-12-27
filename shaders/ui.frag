#version 330 core
in vec2 vUV;
in vec4 vColor;
out vec4 FragColor;

uniform sampler2D uFont;   // single-channel 5x7 pixel font atlas

void main() {
    float a = texture(uFont, vUV).r;
    FragColor = vec4(vColor.rgb, vColor.a * a);
}
