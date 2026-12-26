#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <ArtData.h>

/** The rendered metalwork, made by art/render.py. Only what moves, lights up or carries words is drawn over it. */
namespace art
{
#define OSC_ART(name) inline juce::Image name() { return juce::ImageCache::getFromMemory (artdata::name##_png, artdata::name##_pngSize); }
OSC_ART (knobs) OSC_ART (hubs) OSC_ART (lever_up) OSC_ART (lever_down) OSC_ART (button_up) OSC_ART (button_down)
#undef OSC_ART
inline juce::Image front() { return juce::ImageCache::getFromMemory (artdata::front_jpg, artdata::front_jpgSize); }

/** The part's own radius is 1 in a picture 2.45 wide, which leaves room for its shadow. */
constexpr float spread = 2.45f;
inline void round (juce::Graphics& g, const juce::Image& i, juce::Point<float> c, float radius)
{
    g.setOpacity (1); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (i, juce::Rectangle<float> (radius * spread, radius * spread).withCentre (c));
}
/** Something knurled, pointing at angle. The sheet shows one flute's turn, so the light on it stands still while it turns. */
inline void turned (juce::Graphics& g, const juce::Image& sheet, int flutes, double angle, juce::Point<float> c, float radius)
{
    const int w = sheet.getHeight(), steps = sheet.getWidth() / w; const double flute = juce::MathConstants<double>::twoPi / flutes;
    const double at = (angle / flute - std::floor (angle / flute)) * steps; const int nearest = juce::roundToInt (at);
    g.setOpacity (1); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageTransformed (sheet.getClippedImage ({ nearest % steps * w, 0, w, w }), juce::AffineTransform::translation (-(float) w / 2, -(float) w / 2)
        .rotated ((float) ((at - nearest) * flute / steps)).scaled (radius * spread / (float) w).translated (c));
}
inline void knob (juce::Graphics& g, juce::Point<float> c, float radius, float angle)
{
    turned (g, knobs(), 36, angle, c, radius);
    // The mark is engraved and filled with black: its far edge catches the light.
    const juce::Line<float> mark (c.getPointOnCircumference (radius * 0.30f, angle), c.getPointOnCircumference (radius * 0.76f, angle)); const float wide = juce::jmax (1.6f, radius * 0.085f);
    juce::Path p; p.startNewSubPath (mark.getStart()); p.lineTo (mark.getEnd()); const juce::PathStrokeType stroke (wide, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded);
    g.setColour (juce::Colours::white.withAlpha (0.55f)); g.strokePath (p, stroke, juce::AffineTransform::translation (0.6f, 0.7f)); g.setColour (juce::Colour (0xff101213)); g.strokePath (p, stroke);
}
/** A jewel in one of the rims on the front. light: 0 to 1. */
inline void lamp (juce::Graphics& g, juce::Point<float> c, float radius, juce::Colour colour, float light)
{
    if (light > 0.02f)
    {
        const float r = radius * 2.6f; g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.45f * light), c, colour.withAlpha (0.0f), c.translated (r, 0), true)); g.fillEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (c));
    }
    const auto jewel = juce::Rectangle<float> (2 * radius, 2 * radius).withCentre (c);
    g.setGradientFill (juce::ColourGradient (colour.withMultipliedBrightness (0.35f + 0.65f * light).brighter (0.5f * light), c, colour.withMultipliedBrightness (0.16f + 0.7f * light), c.translated (radius, 0), true)); g.fillEllipse (jewel);
    g.setColour (juce::Colours::white.withAlpha (0.55f)); g.fillEllipse (juce::Rectangle<float> (radius * 0.55f, radius * 0.4f).withCentre (c.translated (-radius * 0.32f, -radius * 0.42f)));
}
}
