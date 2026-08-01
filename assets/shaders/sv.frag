// Shadow volume pass: colour write is disabled by the caller (stencil pass
// only cares about depth test results, not colour). This shader only
// exists so the pipeline is complete; its output is never seen.
out vec4 FragColor;
void main() { FragColor = vec4(0.0); }
