// Smooth gradient wave wallpaper - Shadertoy compatible
void mainImage(out vec4 fragColor, in vec2 fragCoord) {
    vec2 uv = fragCoord / iResolution.xy;
    float t = iTime * 0.15;

    // Subtle wave distortion
    float wave = sin(uv.x * 4.0 + t) * 0.02 + sin(uv.y * 3.0 - t * 0.7) * 0.02;
    uv.y += wave;

    // Deep blue to purple gradient
    vec3 col1 = vec3(0.05, 0.02, 0.15);  // dark purple
    vec3 col2 = vec3(0.02, 0.05, 0.2);   // dark blue
    vec3 col3 = vec3(0.1, 0.02, 0.12);   // dark magenta

    vec3 col = mix(col1, col2, uv.x);
    col = mix(col, col3, uv.y * 0.5);

    // Subtle glow spots
    float g1 = exp(-length(uv - vec2(0.3 + sin(t) * 0.1, 0.7 + cos(t * 0.7) * 0.1)) * 3.0);
    float g2 = exp(-length(uv - vec2(0.7 + cos(t * 0.5) * 0.1, 0.3 + sin(t * 0.8) * 0.1)) * 3.0);

    col += vec3(0.1, 0.05, 0.15) * g1 * 0.3;
    col += vec3(0.05, 0.1, 0.2) * g2 * 0.3;

    fragColor = vec4(col, 1.0);
}
