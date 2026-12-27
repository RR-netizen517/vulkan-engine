#pragma once

// Per-region multiplicative modifiers on the global skin parameters. Values
// around 1.0 mean "use the global control"; palms/soles/face/lips/eyelids
// ship with anatomically motivated defaults. The original eight modifiers keep
// their meaning and defaults; the appended modifiers control regional
// thickness and procedural detail layers.
struct SkinRegionModifiers {
    float elasticity = 1.0f;
    float tension = 1.0f;
    float roughness = 1.0f;
    float pore = 1.0f;
    float wrinkle = 1.0f;
    float sss = 1.0f;
    float oiliness = 1.0f;
    float melanin = 1.0f;

    float thickness = 1.0f;
    float poreFrequency = 1.0f;
    float poreIntensity = 1.0f;
    float microNormal = 1.0f;
    float fineDetail = 1.0f;
    float macroColour = 1.0f;
    float follicle = 1.0f;
    float freckle = 1.0f;

    void sanitize();
};
