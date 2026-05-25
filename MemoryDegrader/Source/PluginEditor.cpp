#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

namespace
{
const std::array<juce::String, 6> parameterIds { "drift", "blur", "ghost", "amount", "wear", "mix" };
const std::array<juce::String, 6> parameterNames { "Drift", "Blur", "Ghost", "Amount", "Wear", "Mix" };

namespace ui
{
constexpr int editorWidth = 860;
constexpr int editorHeight = 500;

constexpr float outerMargin = 18.0f;
constexpr float shellRadius = 34.0f;
constexpr float innerRadius = 28.0f;
constexpr float controlRadius = 24.0f;
constexpr float popupWidth = 112.0f;
constexpr float popupHeight = 42.0f;

constexpr float largeKnobSize = 194.0f;
constexpr float supportKnobSize = 100.0f;
constexpr float topCenterKnobSize = 92.0f;
constexpr float labelHeight = 28.0f;

const auto backgroundColour = juce::Colour (0xff04070d);
const auto backgroundBloomColour = juce::Colour (0xff111a28);
const auto shellTopColour = juce::Colour (0xff1a2431);
const auto shellBottomColour = juce::Colour (0xff0b1018);
const auto shellOutlineColour = juce::Colour (0x38dff4ff);
const auto shellShadowColour = juce::Colour (0xdd020409);
const auto shellInnerColour = juce::Colour (0xff0e1521);
const auto panelTopColour = juce::Colour (0xff121a27);
const auto panelBottomColour = juce::Colour (0xff0c121c);
const auto panelOutlineColour = juce::Colour (0x16ffffff);
const auto panelTextureColour = juce::Colour (0x04ffffff);
const auto headerGlassColour = juce::Colour (0x14e8f6ff);
const auto traceColour = juce::Colour (0xff223246);
const auto traceGlowColour = juce::Colour (0x1c7fd8ff);
const auto accentColour = juce::Colour (0xff9feeff);
const auto accentGlowColour = juce::Colour (0x2a9feeff);
const auto accentHotColour = juce::Colour (0xfff7fcff);
const auto arcBaseColour = juce::Colour (0xff2f3d4f);
const auto knobOuterTopColour = juce::Colour (0xff45556b);
const auto knobOuterBottomColour = juce::Colour (0xff121a25);
const auto knobInnerTopColour = juce::Colour (0xff202b3b);
const auto knobInnerBottomColour = juce::Colour (0xff060b14);
const auto knobRimColour = juce::Colour (0x5affffff);
const auto knobShadowColour = juce::Colour (0xcc04070d);
const auto textColour = juce::Colour (0xffedf7fb);
const auto labelColour = juce::Colour (0xff8da8bb);
const auto tertiaryTextColour = juce::Colour (0xff688296);
const auto popupFillColour = juce::Colour (0xf20b131d);
const auto popupEdgeColour = juce::Colour (0x9fdbf9ff);
}

juce::String formatPercentValue (double value)
{
    return juce::String (value * 100.0, 1) + "%";
}

float hashNoise (int x, int y) noexcept
{
    auto n = static_cast<uint32_t> (x * 374761393 + y * 668265263);
    n = (n ^ (n >> 13)) * 1274126177u;
    return static_cast<float> ((n ^ (n >> 16)) & 0xff) / 255.0f;
}

void drawNoiseOverlay (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour, int step)
{
    for (int y = static_cast<int> (bounds.getY()); y < static_cast<int> (bounds.getBottom()); y += step)
    {
        for (int x = static_cast<int> (bounds.getX()); x < static_cast<int> (bounds.getRight()); x += step)
        {
            const auto alpha = hashNoise (x, y) * 0.028f;
            g.setColour (colour.withAlpha (alpha));
            g.fillRect (static_cast<float> (x), static_cast<float> (y), 1.0f, 1.0f);
        }
    }
}

void fillMetalDisc (juce::Graphics& g, juce::Rectangle<float> bounds, bool highlight)
{
    const auto centre = bounds.getCentre();
    const auto radius = bounds.getWidth() * 0.5f;

    juce::ColourGradient base (ui::knobOuterTopColour, centre.x, bounds.getY(),
                               ui::knobOuterBottomColour, centre.x, bounds.getBottom(), false);
    g.setGradientFill (base);
    g.fillEllipse (bounds);

    juce::ColourGradient bevel (ui::accentHotColour.withAlpha (highlight ? 0.18f : 0.10f), centre.x, bounds.getY() + radius * 0.08f,
                                juce::Colours::transparentBlack, centre.x, centre.y + radius * 0.28f, false);
    g.setGradientFill (bevel);
    g.fillEllipse (bounds.reduced (radius * 0.02f));

    juce::Path specular;
    specular.addPieSegment (bounds.reduced (radius * 0.08f), -2.30f, -0.62f, 0.26f);
    g.setColour (ui::accentHotColour.withAlpha (highlight ? 0.52f : 0.28f));
    g.fillPath (specular);

    juce::ColourGradient brushed (ui::accentHotColour.withAlpha (highlight ? 0.14f : 0.08f), centre.x - radius * 0.34f, centre.y - radius * 0.34f,
                                  juce::Colours::transparentBlack, centre.x + radius * 0.18f, centre.y + radius * 0.40f, false);
    g.setGradientFill (brushed);
    g.fillEllipse (bounds.reduced (radius * 0.10f));

    juce::ColourGradient icySweep (ui::accentColour.withAlpha (highlight ? 0.08f : 0.03f), centre.x - radius * 0.24f, centre.y - radius * 0.18f,
                                   juce::Colours::transparentBlack, centre.x + radius * 0.20f, centre.y + radius * 0.22f, false);
    g.setGradientFill (icySweep);
    g.fillEllipse (bounds.reduced (radius * 0.16f));

    g.setColour (ui::knobRimColour.withAlpha (highlight ? 0.56f : 0.30f));
    g.drawEllipse (bounds.reduced (radius * 0.03f), 1.6f);

    g.setColour (ui::accentHotColour.withAlpha (highlight ? 0.16f : 0.08f));
    g.drawEllipse (bounds.reduced (radius * 0.11f), 0.8f);
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> bounds, float radius)
{
    juce::ColourGradient fill (ui::panelTopColour, bounds.getCentreX(), bounds.getY(),
                               ui::panelBottomColour, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill (fill);
    g.fillRoundedRectangle (bounds, radius);
    g.setColour (ui::accentHotColour.withAlpha (0.035f));
    g.drawRoundedRectangle (bounds.reduced (0.8f), radius, 1.0f);
    g.setColour (ui::panelOutlineColour);
    g.drawRoundedRectangle (bounds, radius, 1.0f);

    auto topSheen = bounds.reduced (14.0f, 0.0f).removeFromTop (24.0f);
    juce::ColourGradient sheen (ui::accentHotColour.withAlpha (0.05f), topSheen.getCentreX(), topSheen.getY(),
                                juce::Colours::transparentBlack, topSheen.getCentreX(), topSheen.getBottom(), false);
    g.setGradientFill (sheen);
    g.fillRoundedRectangle (topSheen, radius * 0.5f);

    auto midEtch = bounds.reduced (46.0f, 0.0f).withHeight (1.0f).withCentre ({ bounds.getCentreX(), bounds.getY() + 38.0f });
    g.setColour (ui::accentHotColour.withAlpha (0.05f));
    g.fillRoundedRectangle (midEtch, 0.5f);

    drawNoiseOverlay (g, bounds.reduced (10.0f), ui::panelTextureColour, 8);
}

juce::Path createRoundedTracePath (juce::Point<float> start,
                                   juce::Point<float> end,
                                   float lead,
                                   float railOffset)
{
    juce::Path raw;
    raw.startNewSubPath (start);

    if (std::abs (start.x - end.x) < 8.0f)
    {
        raw.lineTo (end);
        return raw.createPathWithRoundedCorners (12.0f);
    }

    const auto direction = start.x < end.x ? 1.0f : -1.0f;
    const auto leadPoint = juce::Point<float> (start.x + direction * lead, start.y);
    const auto railX = end.x - direction * railOffset;

    raw.lineTo (leadPoint);
    raw.lineTo (railX, start.y);
    raw.lineTo (railX, end.y);
    raw.lineTo (end);
    return raw.createPathWithRoundedCorners (16.0f);
}

juce::Path createPartialPath (const juce::Path& source, float proportion)
{
    juce::Path partial;
    proportion = juce::jlimit (0.0f, 1.0f, proportion);

    const auto totalLength = source.getLength();
    if (totalLength <= 0.0f || proportion <= 0.0f)
        return partial;

    const auto targetLength = totalLength * proportion;
    const auto firstPoint = source.getPointAlongPath (0.0f);
    partial.startNewSubPath (firstPoint);

    constexpr float step = 5.0f;
    for (float distance = step; distance < targetLength; distance += step)
        partial.lineTo (source.getPointAlongPath (distance));

    partial.lineTo (source.getPointAlongPath (targetLength));
    return partial;
}
}

class MemoryDegraderAudioProcessorEditor::MemoryDegraderLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g,
                           int x,
                           int y,
                           int width,
                           int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        auto bounds = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                              static_cast<float> (width), static_cast<float> (height)).reduced (8.0f);
        const auto isPrimary = slider.getWidth() > 150;
        const auto centre = bounds.getCentre();
        const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto arcThickness = isPrimary ? 7.0f : 5.0f;
        const auto arcRadius = radius - arcThickness - 9.0f;
        const auto currentAngle = juce::jmap (sliderPosProportional, 0.0f, 1.0f, rotaryStartAngle, rotaryEndAngle);
        const auto hovered = slider.isMouseOverOrDragging();

        g.setColour (ui::knobShadowColour.withAlpha (hovered ? 0.72f : 0.48f));
        g.fillEllipse (bounds.translated (0.0f, 10.0f).reduced (radius * 0.07f));

        auto housing = bounds.reduced (radius * 0.02f);
        juce::ColourGradient housingFill (juce::Colour (0xff1b2330), housing.getCentreX(), housing.getY(),
                                          juce::Colour (0xff0b1017), housing.getCentreX(), housing.getBottom(), false);
        g.setGradientFill (housingFill);
        g.fillEllipse (housing);

        g.setColour (ui::accentGlowColour.withAlpha (hovered ? (isPrimary ? 0.11f : 0.08f) : (isPrimary ? 0.04f : 0.02f)));
        g.fillEllipse (housing.expanded (isPrimary ? 6.0f : 3.0f));

        g.setColour (juce::Colour (0x18ffffff));
        g.drawEllipse (housing.reduced (1.0f), 1.0f);

        juce::Path baseArc;
        baseArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (ui::arcBaseColour.withAlpha (0.95f));
        g.strokePath (baseArc, juce::PathStrokeType (arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path glowArc;
        glowArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, currentAngle, true);
        g.setColour (ui::accentColour.withAlpha (hovered ? (isPrimary ? 0.12f : 0.08f) : (isPrimary ? 0.05f : 0.03f)));
        g.strokePath (glowArc, juce::PathStrokeType (arcThickness + (isPrimary ? 3.0f : 2.0f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour ((isPrimary ? ui::accentHotColour : ui::accentColour).withAlpha (0.98f));
        g.strokePath (glowArc, juce::PathStrokeType (arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto outerDisc = bounds.reduced (radius * 0.11f);
        fillMetalDisc (g, outerDisc, hovered || isPrimary);

        g.setColour (ui::knobRimColour.withAlpha (0.48f));
        g.drawEllipse (outerDisc, 1.2f);

        auto innerDisc = outerDisc.reduced (radius * (isPrimary ? 0.12f : 0.14f));
        juce::ColourGradient innerFill (ui::knobInnerTopColour, innerDisc.getCentreX(), innerDisc.getY(),
                                        ui::knobInnerBottomColour, innerDisc.getCentreX(), innerDisc.getBottom(), false);
        g.setGradientFill (innerFill);
        g.fillEllipse (innerDisc);

        auto innerHighlight = innerDisc.reduced (innerDisc.getWidth() * 0.08f);
        juce::ColourGradient innerSpec (ui::accentHotColour.withAlpha (0.15f), innerHighlight.getX() + innerHighlight.getWidth() * 0.28f, innerHighlight.getY() + innerHighlight.getHeight() * 0.18f,
                                        juce::Colours::transparentBlack, innerHighlight.getCentreX(), innerHighlight.getBottom(), false);
        g.setGradientFill (innerSpec);
        g.fillEllipse (innerHighlight);

        g.setColour (ui::knobRimColour.withAlpha (0.38f));
        g.drawEllipse (innerDisc, 1.0f);

        juce::Path indicator;
        const auto indicatorLength = innerDisc.getWidth() * 0.29f;
        const auto indicatorThickness = isPrimary ? 6.4f : 4.8f;
        indicator.addRoundedRectangle (-indicatorThickness * 0.5f, -indicatorLength, indicatorThickness, indicatorLength, indicatorThickness * 0.5f);
        g.setColour (ui::accentHotColour.withAlpha (0.94f));
        g.fillPath (indicator, juce::AffineTransform::rotation (currentAngle).translated (centre.x, centre.y));

        juce::Path indicatorSpec;
        const auto specThickness = juce::jmax (1.4f, indicatorThickness * 0.28f);
        indicatorSpec.addRoundedRectangle (-specThickness * 0.5f, -indicatorLength + 3.0f, specThickness, indicatorLength * 0.74f, specThickness * 0.5f);
        g.setColour (juce::Colours::white.withAlpha (0.40f));
        g.fillPath (indicatorSpec, juce::AffineTransform::rotation (currentAngle).translated (centre.x - indicatorThickness * 0.14f, centre.y - indicatorThickness * 0.12f));
    }
};

MemoryDegraderAudioProcessorEditor::MemoryDegraderAudioProcessorEditor (MemoryDegraderAudioProcessor& processor)
    : AudioProcessorEditor (&processor), audioProcessor (processor), lookAndFeel (std::make_unique<MemoryDegraderLookAndFeel>())
{
    setOpaque (true);
    setSize (ui::editorWidth, ui::editorHeight);
    setLookAndFeel (lookAndFeel.get());

    attachments.reserve (parameterIds.size());

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& knob = knobs[i];
        configureKnob (knob, parameterIds[i] == "amount");
        addAndMakeVisible (knob);

        auto& label = labels[i];
        configureLabel (label, parameterNames[i]);
        addAndMakeVisible (label);

        attachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            audioProcessor.parameters, parameterIds[i], knob));
    }
}

MemoryDegraderAudioProcessorEditor::~MemoryDegraderAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void MemoryDegraderAudioProcessorEditor::configureKnob (juce::Slider& knob, bool isPrimary)
{
    knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.setRotaryParameters (juce::degreesToRadians (215.0f), juce::degreesToRadians (505.0f), true);
    knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    knob.setMouseCursor (juce::MouseCursor::PointingHandCursor);

    knob.onDragStart = [this, &knob]
    {
        updateActiveKnob (&knob, true);
    };

    knob.onDragEnd = [this, &knob]
    {
        updateActiveKnob (knob.isMouseOverOrDragging() ? &knob : nullptr, false);
    };

    knob.onValueChange = [this, &knob]
    {
        if (activeKnob == &knob)
            repaint();
    };

    knob.addMouseListener (this, false);
    juce::ignoreUnused (isPrimary);
}

void MemoryDegraderAudioProcessorEditor::configureLabel (juce::Label& label, const juce::String& text)
{
    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setInterceptsMouseClicks (false, false);
    label.setColour (juce::Label::textColourId, ui::labelColour);
    label.setFont (juce::FontOptions (13.6f));
}

void MemoryDegraderAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (ui::backgroundColour);

    auto local = getLocalBounds().toFloat();
    juce::ColourGradient backgroundFill (ui::backgroundBloomColour, local.getCentreX(), local.getY() + 44.0f,
                                         ui::backgroundColour, local.getCentreX(), local.getBottom(), false);
    g.setGradientFill (backgroundFill);
    g.fillRect (local);

    auto shellBounds = local.reduced (ui::outerMargin);

    g.setColour (ui::shellShadowColour);
    g.fillRoundedRectangle (shellBounds.translated (0.0f, 12.0f).expanded (4.0f), ui::shellRadius + 4.0f);

    juce::ColourGradient shellFill (ui::shellTopColour, shellBounds.getCentreX(), shellBounds.getY(),
                                    ui::shellBottomColour, shellBounds.getCentreX(), shellBounds.getBottom(), false);
    g.setGradientFill (shellFill);
    g.fillRoundedRectangle (shellBounds, ui::shellRadius);

    g.setColour (ui::shellOutlineColour.withAlpha (0.26f));
    g.drawRoundedRectangle (shellBounds, ui::shellRadius, 1.2f);

    auto innerShell = shellBounds.reduced (14.0f);
    juce::ColourGradient innerFill (ui::shellInnerColour.brighter (0.06f), innerShell.getCentreX(), innerShell.getY(),
                                    ui::shellInnerColour, innerShell.getCentreX(), innerShell.getBottom(), false);
    g.setGradientFill (innerFill);
    g.fillRoundedRectangle (innerShell, ui::innerRadius);

    auto shellGlow = innerShell.withSizeKeepingCentre (innerShell.getWidth() * 0.68f, innerShell.getHeight() * 0.72f);
    juce::ColourGradient innerHalo (ui::accentColour.withAlpha (0.045f), shellGlow.getCentreX(), shellGlow.getCentreY() - 34.0f,
                                    juce::Colours::transparentBlack, shellGlow.getCentreX(), shellGlow.getBottom(), true);
    g.setGradientFill (innerHalo);
    g.fillEllipse (shellGlow);

    drawNoiseOverlay (g, innerShell, ui::panelTextureColour, 10);

    auto headerBounds = innerShell.removeFromTop (132.0f).reduced (18.0f, 14.0f);
    auto fieldBounds = innerShell.reduced (18.0f, 10.0f);

    drawPanel (g, headerBounds, ui::controlRadius);
    drawPanel (g, fieldBounds, ui::controlRadius);

    auto headerHighlight = headerBounds.reduced (20.0f, 0.0f).removeFromTop (22.0f);
    juce::ColourGradient gloss (ui::headerGlassColour, headerHighlight.getCentreX(), headerHighlight.getY(),
                                juce::Colours::transparentBlack, headerHighlight.getCentreX(), headerHighlight.getBottom(), false);
    g.setGradientFill (gloss);
    g.fillRoundedRectangle (headerHighlight, 12.0f);

    auto headerSheen = headerBounds.reduced (160.0f, 0.0f).removeFromTop (10.0f);
    juce::ColourGradient headerEdge (ui::accentHotColour.withAlpha (0.018f), headerSheen.getCentreX(), headerSheen.getY(),
                                     juce::Colours::transparentBlack, headerSheen.getCentreX(), headerSheen.getBottom(), false);
    g.setGradientFill (headerEdge);
    g.fillRoundedRectangle (headerSheen, 5.0f);

    auto titleArea = headerBounds.reduced (24.0f, 18.0f);
    auto pillRow = titleArea.removeFromTop (30.0f);
    auto titleRow = titleArea.removeFromTop (60.0f);

    auto drawPill = [&g](juce::Rectangle<float> bounds, const juce::String& text, bool accent)
    {
        juce::ColourGradient fill (accent ? ui::knobOuterTopColour.brighter (0.10f) : ui::knobOuterTopColour.withBrightness (0.12f),
                                   bounds.getCentreX(), bounds.getY(),
                                   accent ? ui::knobOuterBottomColour.brighter (0.02f) : ui::knobOuterBottomColour,
                                   bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (bounds, bounds.getHeight() * 0.5f);
        g.setColour ((accent ? ui::accentColour : ui::knobRimColour).withAlpha (accent ? 0.46f : 0.18f));
        g.drawRoundedRectangle (bounds, bounds.getHeight() * 0.5f, 1.0f);
        g.setColour (accent ? ui::accentHotColour.withAlpha (0.90f) : ui::labelColour.withAlpha (0.90f));
        g.setFont (juce::FontOptions (11.8f));
        g.drawText (text, bounds.toNearestInt(), juce::Justification::centred);
    };

    auto leftPill = pillRow.removeFromLeft (140.0f).withHeight (28.0f);
    auto rightPill = pillRow.removeFromRight (86.0f).withHeight (28.0f);
    drawPill (leftPill, "MEMORY ENGINE", true);
    drawPill (rightPill, "FX", false);

    g.setColour (ui::textColour.withAlpha (0.95f));
    g.setFont (juce::FontOptions (23.0f));
    g.drawText ("M E M O R Y  D E G R A D E R", titleRow.toNearestInt(), juce::Justification::centred);

    auto controlArea = fieldBounds.reduced (22.0f, 10.0f);
    auto topBand = controlArea.removeFromTop (148.0f);
    auto lowerBand = controlArea.removeFromBottom (176.0f);
    auto amountBand = controlArea.reduced (126.0f, 0.0f);

    auto centerGlow = amountBand.withSizeKeepingCentre (226.0f, 226.0f);
    juce::ColourGradient amountHalo (ui::accentColour.withAlpha (0.065f), centerGlow.getCentreX(), centerGlow.getCentreY() - 8.0f,
                                     juce::Colours::transparentBlack, centerGlow.getCentreX(), centerGlow.getBottom(), true);
    g.setGradientFill (amountHalo);
    g.fillEllipse (centerGlow);

    auto fieldFlare = juce::Rectangle<float> (150.0f, 14.0f).withCentre ({ amountBand.getCentreX(), amountBand.getCentreY() - 10.0f });
    juce::ColourGradient fieldSweep (juce::Colours::transparentBlack, fieldFlare.getX(), fieldFlare.getCentreY(),
                                     ui::accentHotColour.withAlpha (0.09f), fieldFlare.getCentreX(), fieldFlare.getCentreY(), false);
    fieldSweep.addColour (1.0, juce::Colours::transparentBlack);
    g.setGradientFill (fieldSweep);
    g.fillRoundedRectangle (fieldFlare, 9.0f);

    auto drawTrace = [&g](const juce::Path& path, float intensity)
    {
        intensity = juce::jlimit (0.0f, 1.0f, intensity);
        const auto highlightPath = createPartialPath (path, intensity);

        g.setColour (ui::traceColour.withAlpha (0.44f));
        g.strokePath (path, juce::PathStrokeType (1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (! highlightPath.isEmpty())
        {
            g.setColour (ui::accentColour.withAlpha (0.07f + intensity * 0.24f));
            g.strokePath (highlightPath, juce::PathStrokeType (3.2f + intensity * 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            g.setColour (ui::accentHotColour.withAlpha (0.05f + intensity * 0.22f));
            g.strokePath (highlightPath, juce::PathStrokeType (1.2f + intensity * 0.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    };

    const auto driftBounds = knobs[0].getBounds().toFloat();
    const auto blurBounds = knobs[1].getBounds().toFloat();
    const auto ghostBounds = knobs[2].getBounds().toFloat();
    const auto amountBounds = knobs[3].getBounds().toFloat();
    const auto wearBounds = knobs[4].getBounds().toFloat();
    const auto mixBounds = knobs[5].getBounds().toFloat();

    const auto driftValue = static_cast<float> (knobs[0].getValue());
    const auto blurValue = static_cast<float> (knobs[1].getValue());
    const auto ghostValue = static_cast<float> (knobs[2].getValue());
    const auto wearValue = static_cast<float> (knobs[4].getValue());
    const auto mixValue = static_cast<float> (knobs[5].getValue());

    const auto driftTrace = createRoundedTracePath ({ driftBounds.getRight() - 4.0f, driftBounds.getCentreY() + 1.0f },
                                                    { amountBounds.getX() + 28.0f, amountBounds.getY() + amountBounds.getHeight() * 0.31f },
                                                    28.0f, 38.0f);
    const auto blurTrace = createRoundedTracePath ({ blurBounds.getCentreX(), blurBounds.getBottom() - 2.0f },
                                                   { amountBounds.getCentreX(), amountBounds.getY() + 12.0f },
                                                   0.0f, 0.0f);
    const auto ghostTrace = createRoundedTracePath ({ ghostBounds.getX() + 4.0f, ghostBounds.getCentreY() + 1.0f },
                                                    { amountBounds.getRight() - 28.0f, amountBounds.getY() + amountBounds.getHeight() * 0.31f },
                                                    28.0f, 38.0f);
    const auto wearTrace = createRoundedTracePath ({ wearBounds.getRight() - 4.0f, wearBounds.getCentreY() },
                                                   { amountBounds.getX() + 32.0f, amountBounds.getBottom() - amountBounds.getHeight() * 0.24f },
                                                   20.0f, 28.0f);
    const auto mixTrace = createRoundedTracePath ({ mixBounds.getX() + 4.0f, mixBounds.getCentreY() },
                                                  { amountBounds.getRight() - 32.0f, amountBounds.getBottom() - amountBounds.getHeight() * 0.24f },
                                                  20.0f, 28.0f);

    drawTrace (driftTrace, driftValue);
    drawTrace (blurTrace, blurValue);
    drawTrace (ghostTrace, ghostValue);
    drawTrace (wearTrace, wearValue);
    drawTrace (mixTrace, mixValue);
}

void MemoryDegraderAudioProcessorEditor::paintOverChildren (juce::Graphics& g)
{
    if (activeKnob == nullptr)
        return;

    const auto popupText = formatPercentValue (activeKnob->getValue());
    auto knobBounds = activeKnob->getBounds().toFloat();
    auto popupBounds = juce::Rectangle<float> (ui::popupWidth, ui::popupHeight)
                           .withCentre ({ knobBounds.getCentreX(), knobBounds.getY() - 20.0f });

    popupBounds.setX (juce::jlimit (24.0f, static_cast<float> (getWidth()) - ui::popupWidth - 24.0f, popupBounds.getX()));

    g.setColour (ui::accentGlowColour.withAlpha (0.22f));
    g.fillRoundedRectangle (popupBounds.expanded (5.0f, 4.0f), 15.0f);

    juce::ColourGradient fill (ui::popupFillColour.brighter (0.06f), popupBounds.getCentreX(), popupBounds.getY(),
                               ui::popupFillColour, popupBounds.getCentreX(), popupBounds.getBottom(), false);
    g.setGradientFill (fill);
    g.fillRoundedRectangle (popupBounds, 14.0f);

    auto sheen = popupBounds.reduced (8.0f, 0.0f).removeFromTop (10.0f);
    juce::ColourGradient sheenFill (ui::accentHotColour.withAlpha (0.10f), sheen.getCentreX(), sheen.getY(),
                                    juce::Colours::transparentBlack, sheen.getCentreX(), sheen.getBottom(), false);
    g.setGradientFill (sheenFill);
    g.fillRoundedRectangle (sheen, 8.0f);

    g.setColour (ui::popupEdgeColour);
    g.drawRoundedRectangle (popupBounds, 14.0f, 1.4f);

    g.setColour (ui::accentHotColour);
    g.setFont (juce::FontOptions (17.8f));
    g.drawText (popupText, popupBounds.toNearestInt(), juce::Justification::centred);
}

void MemoryDegraderAudioProcessorEditor::resized()
{
    auto local = getLocalBounds().toFloat();
    auto shellBounds = local.reduced (ui::outerMargin);
    auto innerShell = shellBounds.reduced (14.0f);
    innerShell.removeFromTop (132.0f);
    auto fieldBounds = innerShell.reduced (18.0f, 10.0f);

    auto controlArea = fieldBounds.reduced (22.0f, 10.0f);
    auto topBand = controlArea.removeFromTop (148.0f);
    auto lowerBand = controlArea.removeFromBottom (176.0f);
    auto amountBand = controlArea.reduced (126.0f, 0.0f);

    auto setKnobBounds = [this](size_t index, juce::Rectangle<float> knobBounds)
    {
        knobs[index].setBounds (knobBounds.toNearestInt());

        if (index == 3)
        {
            labels[index].setJustificationType (juce::Justification::centred);
            auto labelBounds = juce::Rectangle<float> (knobBounds.getX() - 16.0f,
                                                       knobBounds.getBottom() + 6.0f,
                                                       knobBounds.getWidth() + 32.0f,
                                                       ui::labelHeight);
            labels[index].setBounds (labelBounds.toNearestInt());
        }
        else
        {
            labels[index].setJustificationType (juce::Justification::centredLeft);
            auto labelBounds = juce::Rectangle<float> (knobBounds.getRight() + 12.0f,
                                                       knobBounds.getCentreY() - ui::labelHeight * 0.5f,
                                                       92.0f,
                                                       ui::labelHeight);
            labels[index].setBounds (labelBounds.toNearestInt());
        }
    };

    const auto topSideY = topBand.getCentreY() - ui::supportKnobSize * 0.5f + 10.0f;
    const auto topCenterY = topBand.getY() - 10.0f;
    const auto bottomY = lowerBand.getCentreY() - ui::supportKnobSize * 0.5f - 2.0f;
    const auto amountY = lowerBand.getCentreY() - ui::largeKnobSize * 0.5f - 18.0f;

    setKnobBounds (0, { topBand.getX() + 40.0f, topSideY, ui::supportKnobSize, ui::supportKnobSize });
    setKnobBounds (1, { amountBand.getCentreX() - ui::topCenterKnobSize * 0.5f, topCenterY, ui::topCenterKnobSize, ui::topCenterKnobSize });
    setKnobBounds (2, { topBand.getRight() - ui::supportKnobSize - 40.0f, topSideY, ui::supportKnobSize, ui::supportKnobSize });

    setKnobBounds (3, { amountBand.getCentreX() - ui::largeKnobSize * 0.5f, amountY, ui::largeKnobSize, ui::largeKnobSize });

    setKnobBounds (4, { lowerBand.getX() + 72.0f, bottomY, ui::supportKnobSize, ui::supportKnobSize });
    setKnobBounds (5, { lowerBand.getRight() - ui::supportKnobSize - 72.0f, bottomY, ui::supportKnobSize, ui::supportKnobSize });
}

void MemoryDegraderAudioProcessorEditor::updateActiveKnob (juce::Slider* slider, bool isDragging)
{
    activeKnob = slider;
    activeKnobIsDragging = isDragging;
    repaint();
}

int MemoryDegraderAudioProcessorEditor::getKnobIndex (juce::Slider* slider) const
{
    for (size_t i = 0; i < knobs.size(); ++i)
        if (&knobs[i] == slider)
            return static_cast<int> (i);

    return -1;
}

void MemoryDegraderAudioProcessorEditor::mouseEnter (const juce::MouseEvent& event)
{
    if (auto* slider = dynamic_cast<juce::Slider*> (event.eventComponent))
        updateActiveKnob (slider, activeKnobIsDragging && activeKnob == slider);
}

void MemoryDegraderAudioProcessorEditor::mouseExit (const juce::MouseEvent& event)
{
    if (auto* slider = dynamic_cast<juce::Slider*> (event.eventComponent))
        if (! activeKnobIsDragging || activeKnob != slider)
            updateActiveKnob (nullptr, false);
}

void MemoryDegraderAudioProcessorEditor::mouseMove (const juce::MouseEvent& event)
{
    if (auto* slider = dynamic_cast<juce::Slider*> (event.eventComponent))
        updateActiveKnob (slider, activeKnobIsDragging && activeKnob == slider);
}
