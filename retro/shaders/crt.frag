#version 440
// An old television: lines with dark gaps between them, bright ones thicker than dark ones,
// stripes of red, green and blue, soft edges and slightly darker corners.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 picture;    // where the picture is: x, y, width and height, in pixels
    vec2 pixels;     // the size of the whole view
    vec2 frame;      // the size of the picture as the console draws it
};
layout(binding = 1) uniform sampler2D source;

vec3 light(vec2 at)
{
    vec3 c = texture(source, at).rgb;
    return c * c;   // near enough to the curve of the screen, and cheap
}

void main()
{
    vec2 here = qt_TexCoord0 * pixels;
    vec2 inside = (here - picture.xy) / picture.zw;
    if (inside.x < 0.0 || inside.y < 0.0 || inside.x > 1.0 || inside.y > 1.0) {
        fragColor = vec4(0.0, 0.0, 0.0, qt_Opacity);
        return;
    }

    // Edges run into each other sideways, by less than half a pixel of the console.
    float side = 0.45 * picture.z / frame.x / pixels.x;
    vec3 c = light(qt_TexCoord0) * 0.6
           + light(qt_TexCoord0 - vec2(side, 0.0)) * 0.2
           + light(qt_TexCoord0 + vec2(side, 0.0)) * 0.2;

    // A television has some 240 lines; a picture with more was drawn in two halves.
    float lines = frame.y > 300.0 ? frame.y * 0.5 : frame.y;
    float height = picture.w / lines;   // of a line, on our screen
    if (height > 1.6) {
        // With two rows for a line the beam goes through the first one, otherwise the gap
        // would fall exactly between them and not be seen.
        float middle = height < 2.5 ? 0.5 / height : 0.5;
        float away = abs(fract(inside.y * lines) - middle);
        away = min(away, 1.0 - away);
        float bright = max(c.r, max(c.g, c.b));
        float width = mix(0.26, 0.42, bright);
        c *= mix(0.22, 1.0, exp(-0.5 * away * away / (width * width)));
    }

    int stripe = int(mod(here.x, 3.0));
    vec3 mask = vec3(0.86);
    if (stripe == 0)
        mask.r = 1.12;
    else if (stripe == 1)
        mask.g = 1.12;
    else
        mask.b = 1.12;
    c *= mask;

    vec2 corner = inside * (1.0 - inside);
    c *= 0.72 + 0.28 * clamp(pow(corner.x * corner.y * 16.0, 0.35), 0.0, 1.0);

    // What the gaps take away is given back.
    fragColor = vec4(sqrt(min(c * 1.45, 1.0)), 1.0) * qt_Opacity;
}
