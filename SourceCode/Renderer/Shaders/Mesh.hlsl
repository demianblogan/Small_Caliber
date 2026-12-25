struct VertexInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
};

struct PixelInput
{
    float4 position : SV_Position;
    float3 normal : NORMAL;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

// TODO(Renderer): the camera replaces this. Until then the mesh is turned by 30 degrees and tilted by 35, so that three
// sides of a cube can be seen, and squeezed for a screen of 16:9.
float4 ProjectWithoutCamera(float3 position)
{
    const float turn = radians(30.0);
    const float tilt = radians(35.0);
    const float3x3 turnMatrix = float3x3(cos(turn), 0.0, sin(turn), 0.0, 1.0, 0.0, -sin(turn), 0.0, cos(turn));
    const float3x3 tiltMatrix = float3x3(1.0, 0.0, 0.0, 0.0, cos(tilt), -sin(tilt), 0.0, sin(tilt), cos(tilt));

    const float3 turned = mul(tiltMatrix, mul(turnMatrix, position));

    // Z points at the viewer, but depth grows away from the viewer, from 0 to 1.
    return float4(turned.x * 9.0 / 16.0, turned.y, 0.5 - turned.z * 0.25, 1.0);
}

PixelInput VertexMain(VertexInput input)
{
    PixelInput output;
    output.position = ProjectWithoutCamera(input.position);
    output.normal = input.normal;

    return output;
}

PixelOutput PixelMain(PixelInput input)
{
    // There is no light yet: every side gets a color from the direction it looks in.
    PixelOutput output;
    output.color = float4(normalize(input.normal) * 0.5 + 0.5, 1.0);

    return output;
}
