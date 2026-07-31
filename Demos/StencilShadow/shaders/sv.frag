// Shadow volume pass: colour write is disabled externally (glColorMask off).
// This shader only exists so the pipeline is complete; its output is never seen.
out vec4 FragColor;
void main() { FragColor = vec4(0.0); }
