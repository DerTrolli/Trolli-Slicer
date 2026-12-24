#version 110

#define INTENSITY_CORRECTION 0.6

// normalized values for (-0.6/1.31, 0.6/1.31, 1./1.31)
const vec3 LIGHT_TOP_DIR = vec3(-0.4574957, 0.4574957, 0.7624929);
#define LIGHT_TOP_DIFFUSE    (0.8 * INTENSITY_CORRECTION)
#define LIGHT_TOP_SPECULAR   (0.125 * INTENSITY_CORRECTION)
#define LIGHT_TOP_SHININESS  20.0

// normalized values for (1./1.43, 0.2/1.43, 1./1.43)
const vec3 LIGHT_FRONT_DIR = vec3(0.6985074, 0.1397015, 0.6985074);
#define LIGHT_FRONT_DIFFUSE  (0.3 * INTENSITY_CORRECTION)

#define INTENSITY_AMBIENT    0.3

const vec3  ZERO    = vec3(0.0, 0.0, 0.0);
const float EPSILON = 0.0001;
//BBS: add grey and orange
//const vec3 GREY = vec3(0.9, 0.9, 0.9);
const vec3 ORANGE = vec3(0.8, 0.4, 0.0);
const vec3 LightRed = vec3(0.78, 0.0, 0.0);
const vec3 LightBlue = vec3(0.73, 1.0, 1.0);
uniform vec4 uniform_color;
uniform bool use_vertex_color;

uniform bool volume_mirrored;

uniform mat4 view_model_matrix;
uniform mat3 view_normal_matrix;

varying vec3 clipping_planes_dots;
varying vec4 model_pos;
varying vec4 world_pos;
varying vec4 vertex_color;

struct SlopeDetection
{
    bool actived;
	 float normal_z;
    mat3 volume_world_normal_matrix;
};
uniform SlopeDetection slope;

//BBS: add wireframe logic
varying vec3 barycentric_coordinates;
float edgeFactor(float lineWidth) {
    vec3 d = fwidth(barycentric_coordinates);
    vec3 a3 = smoothstep(vec3(0.0), d * lineWidth, barycentric_coordinates);
    return min(min(a3.x, a3.y), a3.z);
}

vec3 wireframe(vec3 fill, vec3 stroke, float lineWidth) {
    return mix(stroke, fill, edgeFactor(lineWidth));
	//if (any(lessThan(barycentric_coordinates, vec3(0.005, 0.005, 0.005))))
	//	return vec3(1.0, 0.0, 0.0);
	//else
	//	return fill;
}

vec3 getWireframeColor(vec3 fill) {
    float brightness = 0.2126 * fill.r + 0.7152 * fill.g + 0.0722 * fill.b;
    return (brightness > 0.75) ? vec3(0.11, 0.165, 0.208) : vec3(0.988, 0.988, 0.988);
}
uniform bool show_wireframe;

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
uniform vec2  gradient_lines[GRADIENT_LINES];                       // painted lines with a range of their own: position * x + y; 0 = the whole ramp
uniform int   gradient_line;                                        // which of them, for uniform-colour draws
uniform vec4  gradient_plane[GRADIENT_SLOTS];                       // position on the ramp (one repeat is 0..1) = dot(xyz, world position) + w

vec3 gradient_color(int slot, int line, vec3 pos)
{
    vec3 col = vec3(0.5);
    for (int s = 0; s < GRADIENT_SLOTS; ++s) {
        if (s == slot) {
            float t = (dot(gradient_plane[s].xyz, pos) + gradient_plane[s].w) * gradient_lines[line].x + gradient_lines[line].y;
            t = (gradient_repeats[s] > 0.5 ? fract(t) : clamp(t, 0.0, 1.0)) * float(GRADIENT_POINTS - 1);
            for (int p = 0; p < GRADIENT_POINTS - 1; ++p) {
                if (t >= float(p))
                    col = mix(gradient_lut[s * GRADIENT_POINTS + p], gradient_lut[s * GRADIENT_POINTS + p + 1], t - float(p));
            }
        }
    }
    return col;
}

uniform bool gradient_markers;                                      // outline both ends of the ramp (painting tool)

// True on a thin line where the ramp begins or ends, or where a repeating one starts again. pos_dx, pos_dy = change of the position from pixel to pixel.
// Faces that lie flat at an end of the ramp (the top of a cube) keep their colour.
bool gradient_end_marker(int slot, int line, vec3 pos, vec3 pos_dx, vec3 pos_dy)
{
    bool marker = false;
    for (int s = 0; s < GRADIENT_SLOTS; ++s) {
        if (s == slot) {
            vec3  axis      = gradient_plane[s].xyz * gradient_lines[line].x;
            float t         = dot(axis, pos) + gradient_plane[s].w * gradient_lines[line].x + gradient_lines[line].y;
            float t_step    = abs(dot(axis, pos_dx)) + abs(dot(axis, pos_dy));
            float axis_size = length(axis); // ramp per mm
            vec3  normal    = cross(pos_dx, pos_dy);
            bool  flat_face = length(cross(axis, normal)) < 0.1 * axis_size * length(normal);
            float to_end    = gradient_repeats[s] > 0.5 ? abs(t - floor(t + 0.5)) : min(abs(t), abs(t - 1.0));
            marker = !flat_face && to_end < max(t_step * 1.5, 0.05 * axis_size);
        }
    }
    return marker;
}
// -------------------------------------------------------------------------------------------------------------------

void main()
{
    if (any(lessThan(clipping_planes_dots, ZERO)))
        discard;
    vec4 paint_color = use_vertex_color ? vertex_color : uniform_color;
    if (use_vertex_color && paint_color.a <= 0.0)
        discard;
    vec3  color = paint_color.rgb;
    float alpha = paint_color.a;

    // Gradient ramp: vertex-colour draws carry the ramp number (1..GRADIENT_SLOTS) in the alpha byte, uniform-colour draws use gradient_slot.
    vec3  pos_dx = dFdx(world_pos.xyz);
    vec3  pos_dy = dFdy(world_pos.xyz);
    int   gslot = 0;
    int   gline = 0;
    if (use_vertex_color) {
        float alpha_byte = paint_color.a * 255.0;
        if (alpha_byte > 0.5 && alpha_byte < float(GRADIENT_SLOTS) + 0.5)
            gslot = int(alpha_byte + 0.5);
        gline = gslot > 0 ? int(paint_color.r * 255.0 + 0.5) : 0; // the red byte carries the line, the ramp makes the colour
    } else {
        gslot = gradient_slot;
        gline = gradient_line;
    }
    if (gslot > 0) {
        color = gradient_color(gslot - 1, gline, world_pos.xyz);
        alpha = 1.0;
        if (gradient_markers && gradient_end_marker(gslot - 1, gline, world_pos.xyz, pos_dx, pos_dy))
            color = (dot(color, vec3(0.299, 0.587, 0.114)) > 0.5) ? vec3(0.08) : vec3(1.0);
    }

    vec3 triangle_normal = normalize(cross(dFdx(model_pos.xyz), dFdy(model_pos.xyz)));
#ifdef FLIP_TRIANGLE_NORMALS
    triangle_normal = -triangle_normal;
#endif

    if (volume_mirrored)
        triangle_normal = -triangle_normal;

    vec3 transformed_normal = normalize(slope.volume_world_normal_matrix * triangle_normal);
     
    if (slope.actived) {
        if(world_pos.z<0.1&&world_pos.z>-0.1)
         {
              color = LightBlue;
              alpha = 1.0;
         }
         else if( transformed_normal.z < slope.normal_z - EPSILON)
        {
            color = color * 0.5 + LightRed * 0.5;
            alpha = 1.0;
        }
    }
    // First transform the normal into camera space and normalize the result.
    vec3 eye_normal = normalize(view_normal_matrix * triangle_normal);

    // Compute the cos of the angle between the normal and lights direction. The light is directional so the direction is constant for every vertex.
    // Since these two are normalized the cosine is the dot product. We also need to clamp the result to the [0,1] range.
    float NdotL = max(dot(eye_normal, LIGHT_TOP_DIR), 0.0);

    // x = diffuse, y = specular;
    vec2 intensity = vec2(0.0);
    intensity.x = INTENSITY_AMBIENT + NdotL * LIGHT_TOP_DIFFUSE;
    vec3 position = (view_model_matrix * model_pos).xyz;
    intensity.y = LIGHT_TOP_SPECULAR * pow(max(dot(-normalize(position), reflect(-LIGHT_TOP_DIR, eye_normal)), 0.0), LIGHT_TOP_SHININESS);

    // Perform the same lighting calculation for the 2nd light source (no specular applied).
    NdotL = max(dot(eye_normal, LIGHT_FRONT_DIR), 0.0);
    intensity.x += NdotL * LIGHT_FRONT_DIFFUSE;

    if (show_wireframe) {
        vec3 wireframeColor = show_wireframe ? getWireframeColor(color) : color;
        vec3 triangleColor = wireframe(color, wireframeColor, 1.0);
        gl_FragColor = vec4(vec3(intensity.y) + triangleColor * intensity.x, alpha);
    }
    else {
        gl_FragColor = vec4(vec3(intensity.y) + color * intensity.x, alpha);
    }
}
