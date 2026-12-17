// BE-3 Hive's arming light: a red glow on a small sphere over the arming cap (fx_socket), blinking 2.5 times a second
// (a 30% on-pulse, under the 3 a second limit for photosensitive players). The mod shows the sphere only once the
// Hive is armed (hive.c, HiveLight), so the blink runs from the arming on.
#include "hellforge_shader_transparent.hlsli"

Out main(In i)
{
    float t = frac(hf_time() * 2.5);
    float on = smoothstep(0.0, 0.04, t) * (1.0 - smoothstep(0.26, 0.34, t));
    float f = hf_facing(i);
    float core = pow(f, 6.0);                  // the bright lens in the middle
    float halo = pow(f, 1.5) * 0.35;           // the glow round it, fading to the sphere's edge
    float3 red = float3(1.0, 0.06, 0.02);
    float3 c = red * (40.0 * core + 8.0 * halo) + float3(6.0, 2.0, 1.0) * core * core;
    float a = saturate(core + halo) * on * hf_opacity();
    return hf_transparent(i, c, a);
}
