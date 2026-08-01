
// Compact single-pass FXAA (luma edge search + sub-pixel shift), the same
// family of algorithm as Timothy Lottes' FXAA 3.11. Runs last, on the LDR
// (already tonemapped) image.

in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uInputTex;
uniform vec3 uTexelSize; // .xy

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main()
{
    vec2 texel = uTexelSize.xy;

    vec3 rgbCenter = texture(uInputTex, vUV).rgb;
    float lumaCenter = luma(rgbCenter);
    float lumaUp    = luma(texture(uInputTex, vUV + vec2(0.0,  texel.y)).rgb);
    float lumaDown  = luma(texture(uInputTex, vUV + vec2(0.0, -texel.y)).rgb);
    float lumaLeft  = luma(texture(uInputTex, vUV + vec2(-texel.x, 0.0)).rgb);
    float lumaRight = luma(texture(uInputTex, vUV + vec2( texel.x, 0.0)).rgb);

    float lumaMin = min(lumaCenter, min(min(lumaUp, lumaDown), min(lumaLeft, lumaRight)));
    float lumaMax = max(lumaCenter, max(max(lumaUp, lumaDown), max(lumaLeft, lumaRight)));
    float lumaRange = lumaMax - lumaMin;

    const float EDGE_THRESHOLD_MIN = 0.0312;
    const float EDGE_THRESHOLD_MAX = 0.125;
    if (lumaRange < max(EDGE_THRESHOLD_MIN, lumaMax * EDGE_THRESHOLD_MAX))
    {
        FragColor = vec4(rgbCenter, 1.0);
        return;
    }

    float lumaUL = luma(texture(uInputTex, vUV + vec2(-texel.x,  texel.y)).rgb);
    float lumaUR = luma(texture(uInputTex, vUV + vec2( texel.x,  texel.y)).rgb);
    float lumaDL = luma(texture(uInputTex, vUV + vec2(-texel.x, -texel.y)).rgb);
    float lumaDR = luma(texture(uInputTex, vUV + vec2( texel.x, -texel.y)).rgb);

    float edgeVert = abs(lumaUL + lumaDL - 2.0 * lumaLeft)
                   + 2.0 * abs(lumaUp + lumaDown - 2.0 * lumaCenter)
                   + abs(lumaUR + lumaDR - 2.0 * lumaRight);
    float edgeHorz = abs(lumaUL + lumaUR - 2.0 * lumaUp)
                   + 2.0 * abs(lumaLeft + lumaRight - 2.0 * lumaCenter)
                   + abs(lumaDL + lumaDR - 2.0 * lumaDown);

    bool isHorizontal = edgeHorz >= edgeVert;

    float luma1 = isHorizontal ? lumaDown : lumaLeft;
    float luma2 = isHorizontal ? lumaUp   : lumaRight;
    float gradient1 = luma1 - lumaCenter;
    float gradient2 = luma2 - lumaCenter;
    bool is1Steepest = abs(gradient1) >= abs(gradient2);
    float gradientScaled = 0.25 * max(abs(gradient1), abs(gradient2));

    float stepLength = isHorizontal ? texel.y : texel.x;
    float lumaLocalAverage;
    if (is1Steepest)
    {
        stepLength = -stepLength;
        lumaLocalAverage = 0.5 * (luma1 + lumaCenter);
    }
    else
    {
        lumaLocalAverage = 0.5 * (luma2 + lumaCenter);
    }

    vec2 currentUV = vUV;
    if (isHorizontal) currentUV.y += stepLength * 0.5;
    else               currentUV.x += stepLength * 0.5;

    vec2 offset = isHorizontal ? vec2(texel.x, 0.0) : vec2(0.0, texel.y);
    vec2 uv1 = currentUV - offset;
    vec2 uv2 = currentUV + offset;

    float lumaEnd1 = luma(texture(uInputTex, uv1).rgb) - lumaLocalAverage;
    float lumaEnd2 = luma(texture(uInputTex, uv2).rgb) - lumaLocalAverage;
    bool reached1 = abs(lumaEnd1) >= gradientScaled;
    bool reached2 = abs(lumaEnd2) >= gradientScaled;
    bool reachedBoth = reached1 && reached2;

    const int ITERATIONS = 8;
    for (int i = 0; i < ITERATIONS && !reachedBoth; ++i)
    {
        if (!reached1)
        {
            uv1 -= offset;
            lumaEnd1 = luma(texture(uInputTex, uv1).rgb) - lumaLocalAverage;
            reached1 = abs(lumaEnd1) >= gradientScaled;
        }
        if (!reached2)
        {
            uv2 += offset;
            lumaEnd2 = luma(texture(uInputTex, uv2).rgb) - lumaLocalAverage;
            reached2 = abs(lumaEnd2) >= gradientScaled;
        }
        reachedBoth = reached1 && reached2;
    }

    float distance1 = isHorizontal ? (vUV.x - uv1.x) : (vUV.y - uv1.y);
    float distance2 = isHorizontal ? (uv2.x - vUV.x) : (uv2.y - vUV.y);
    bool isDirection1 = distance1 < distance2;
    float distanceFinal = min(distance1, distance2);
    float edgeThickness = distance1 + distance2;
    float pixelOffset = -distanceFinal / edgeThickness + 0.5;

    bool isLumaCenterSmaller = lumaCenter < lumaLocalAverage;
    bool correctVariation = ((isDirection1 ? lumaEnd1 : lumaEnd2) < 0.0) != isLumaCenterSmaller;
    float finalOffset = correctVariation ? pixelOffset : 0.0;

    vec2 finalUV = vUV;
    if (isHorizontal) finalUV.y += finalOffset * stepLength;
    else               finalUV.x += finalOffset * stepLength;

    FragColor = vec4(texture(uInputTex, finalUV).rgb, 1.0);
}
