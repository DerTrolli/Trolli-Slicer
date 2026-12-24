#version 110

uniform bool ban_light;
uniform vec4 uniform_color;
uniform float emission_factor;

// x = tainted, y = specular;
varying vec2 intensity;
//varying float drop;
varying vec4 world_pos;

// ---- Full Spectrum gradient preview -------------------------------------------------------------------------------
// A gradient mixed filament is drawn as a colour ramp instead of one averaged colour. The ramps and the planes that say
// which way they run come from the application (GradientPreview.cpp); with the defaults below
// (gradient_slot = 0, no ramp uploaded) nothing changes.
#define GRADIENT_SLOTS  6
#define GRADIENT_POINTS 13
uniform int   gradient_slot;                                        // 0 = off, 1..GRADIENT_SLOTS = ramp for uniform-colour draws
uniform vec3  gradient_lut[GRADIENT_SLOTS * GRADIENT_POINTS];       // ramp colours, from the start to the end of one repeat
uniform float gradient_repeats[GRADIENT_SLOTS];                     // 1 = starts again at every whole position, 0 = keeps its end colours
#define GRADIENT_LINES  96
uniform vec4  gradient_lines[GRADIENT_LINES];                       // painted lines that run by themselves have a plane of their own; 0 = the one of the ramp
uniform int   gradient_line;                                        // which of them, for uniform-colour draws
uniform vec4  gradient_plane[GRADIENT_SLOTS];                       // position on the ramp (one repeat is 0..1) = dot(xyz, world position) + w

vec3 gradient_color(int slot, int line, vec3 pos)
{
    vec3 col = vec3(0.5);
    for (int s = 0; s < GRADIENT_SLOTS; ++s) {
        if (s == slot) {
            vec4  plane = line > 0 ? gradient_lines[line] : gradient_plane[s];
            float t = dot(plane.xyz, pos) + plane.w;
            t = (gradient_repeats[s] > 0.5 ? fract(t) : clamp(t, 0.0, 1.0)) * float(GRADIENT_POINTS - 1);
            for (int p = 0; p < GRADIENT_POINTS - 1; ++p) {
                if (t >= float(p))
                    col = mix(gradient_lut[s * GRADIENT_POINTS + p], gradient_lut[s * GRADIENT_POINTS + p + 1], t - float(p));
            }
        }
    }
    return col;
}
// -------------------------------------------------------------------------------------------------------------------

void main()
{
    if (world_pos.z < 0.0)
        discard;
    if(ban_light){
       gl_FragColor = uniform_color;
    } else{
       vec3 color = gradient_slot > 0 ? gradient_color(gradient_slot - 1, gradient_line, world_pos.xyz) : uniform_color.rgb;
       gl_FragColor = vec4(vec3(intensity.y) + color * (intensity.x + emission_factor), uniform_color.a);
    }
}
