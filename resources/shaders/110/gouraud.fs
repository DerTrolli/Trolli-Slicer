#version 110

const vec3 ZERO = vec3(0.0, 0.0, 0.0);
//BBS: add grey and orange
//const vec3 GREY = vec3(0.9, 0.9, 0.9);
const vec3 ORANGE = vec3(0.8, 0.4, 0.0);
const vec3 LightRed = vec3(0.78, 0.0, 0.0);
const vec3 LightBlue = vec3(0.73, 1.0, 1.0);
const float EPSILON = 0.0001;

struct PrintVolumeDetection
{
	// 0 = rectangle, 1 = circle, 2 = custom, 3 = invalid
	int type;
    // type = 0 (rectangle):
    // x = min.x, y = min.y, z = max.x, w = max.y
    // type = 1 (circle):
    // x = center.x, y = center.y, z = radius
	vec4 xy_data;
    // x = min z, y = max z
	vec2 z_data;
};

struct SlopeDetection
{
    bool actived;
	float normal_z;
    mat3 volume_world_normal_matrix;
};

uniform vec4 uniform_color;
uniform bool use_color_clip_plane;
uniform vec4 uniform_color_clip_plane_1;
uniform vec4 uniform_color_clip_plane_2;
uniform SlopeDetection slope;

// ---- Full Spectrum gradient preview -------------------------------------------------------------------------------
// A gradient mixed filament is drawn as a colour ramp instead of one averaged colour. The ramps and the planes that say
// which way they run come from the application (GradientPreview.cpp); with the defaults below
// (gradient_slot = 0, no ramp uploaded) nothing changes.
#define GRADIENT_SLOTS  6
#define GRADIENT_POINTS 7
#define GRADIENT_LUT(s, p, c) gradient_lut[((s) * GRADIENT_POINTS + (p)) * 3 + (c)]
uniform int   gradient_slot;                                        // 0 = off, 1..GRADIENT_SLOTS = ramp for uniform-colour draws
uniform float gradient_lut[GRADIENT_SLOTS * GRADIENT_POINTS * 3];   // ramp colours, from the 0 % end to the 100 % end
uniform vec4  gradient_plane[GRADIENT_SLOTS];                       // position on the ramp (0..1) = dot(xyz, world position) + w

vec3 gradient_color(int slot, vec3 pos)
{
    vec3 col = vec3(0.5);
    for (int s = 0; s < GRADIENT_SLOTS; ++s) {
        if (s == slot) {
            float t = clamp(dot(gradient_plane[s].xyz, pos) + gradient_plane[s].w, 0.0, 1.0) * float(GRADIENT_POINTS - 1);
            for (int p = 0; p < GRADIENT_POINTS - 1; ++p) {
                if (t >= float(p))
                    col = mix(vec3(GRADIENT_LUT(s, p, 0), GRADIENT_LUT(s, p, 1), GRADIENT_LUT(s, p, 2)),
                              vec3(GRADIENT_LUT(s, p + 1, 0), GRADIENT_LUT(s, p + 1, 1), GRADIENT_LUT(s, p + 1, 2)),
                              t - float(p));
            }
        }
    }
    return col;
}
// -------------------------------------------------------------------------------------------------------------------


#ifdef ENABLE_ENVIRONMENT_MAP
    uniform sampler2D environment_tex;
    uniform bool use_environment_tex;
#endif // ENABLE_ENVIRONMENT_MAP

uniform PrintVolumeDetection print_volume;

varying vec3 clipping_planes_dots;
varying float color_clip_plane_dot;

// x = diffuse, y = specular;
varying vec2 intensity;

varying vec4 world_pos;
varying float world_normal_z;
varying vec3 eye_normal;

void main()
{
    if (any(lessThan(clipping_planes_dots, ZERO)))
        discard;

    vec4 color;
	if (use_color_clip_plane) {
		color.rgb = (color_clip_plane_dot < 0.0) ? uniform_color_clip_plane_1.rgb : uniform_color_clip_plane_2.rgb;
		color.a = uniform_color.a;
    }
    else
	    color = uniform_color;

    // the cut tool's colours for the two halves come first
    if (gradient_slot > 0 && !use_color_clip_plane)
        color.rgb = gradient_color(gradient_slot - 1, world_pos.xyz);

    if (slope.actived) {
         if(world_pos.z<0.1&&world_pos.z>-0.1)
         {
                color.rgb = LightBlue;
                color.a = 0.8;
         }
         else if( world_normal_z < slope.normal_z - EPSILON)
         {
                color.rgb = color.rgb * 0.5 + LightRed * 0.5;
                color.a = 0.8;
         }
    }
    // if the fragment is outside the print volume -> use darker color
	vec3 pv_check_min = ZERO;
	vec3 pv_check_max = ZERO;
    if (print_volume.type == 0) {
		// rectangle
		pv_check_min = world_pos.xyz - vec3(print_volume.xy_data.x, print_volume.xy_data.y, print_volume.z_data.x);
		pv_check_max = world_pos.xyz - vec3(print_volume.xy_data.z, print_volume.xy_data.w, print_volume.z_data.y);
	}
	else if (print_volume.type == 1) {
		// circle
		float delta_radius = print_volume.xy_data.z - distance(world_pos.xy, print_volume.xy_data.xy);
		pv_check_min = vec3(delta_radius, 0.0, world_pos.z - print_volume.z_data.x);
		pv_check_max = vec3(0.0, 0.0, world_pos.z - print_volume.z_data.y);
	}
	color.rgb = (any(lessThan(pv_check_min, ZERO)) || any(greaterThan(pv_check_max, ZERO))) ? mix(color.rgb, ZERO, 0.3333) : color.rgb;

#ifdef ENABLE_ENVIRONMENT_MAP
    if (use_environment_tex)
        gl_FragColor = vec4(0.45 * texture(environment_tex, normalize(eye_normal).xy * 0.5 + 0.5).xyz + 0.8 * color.rgb * intensity.x, color.a);
    else
#endif
        gl_FragColor = vec4(vec3(intensity.y) + color.rgb * intensity.x, color.a);
}
