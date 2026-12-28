#version 450
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 outColor;

layout(std140, set = 0, binding = 0) uniform Scene {
    vec4 field;     // width of the field, number of balls, height of a pixel
    vec4 balls[32]; // position, radius, hue (0..1)
};

vec3 hue(float h) {
    return clamp(abs(fract(h + vec3(0.0, 2.0, 1.0) / 3.0) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
}

void main() {
    vec2 p = uv * vec2(field.x, 1.0);
    vec3 color = mix(vec3(0.10, 0.09, 0.20), vec3(0.20, 0.12, 0.30), uv.y);
    int count = int(field.y);
    for (int i = 0; i < count; ++i) {
        float inside = balls[i].z - distance(p, balls[i].xy);
        vec3 ball = mix(vec3(1.0), hue(balls[i].w), 0.7);
        color = mix(color, ball, smoothstep(-field.z, field.z, inside));
    }
    outColor = vec4(color, 1.0);
}
