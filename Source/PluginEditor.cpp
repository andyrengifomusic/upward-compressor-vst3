#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

CustomFaderLookAndFeel::CustomFaderLookAndFeel() {}

void CustomFaderLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                               float sliderPos, float minSliderPos, float maxSliderPos,
                                               const juce::Slider::SliderStyle style, juce::Slider& slider)
{
    juce::ignoreUnused (y, height, minSliderPos, maxSliderPos, style);

    const auto id = slider.getComponentID();
    const bool isLow    = (id == "low");
    const bool isHigh   = (id == "high");
    const bool isOutput = (!isLow && !isHigh);

    const float capW = isOutput ? 80.0f : 48.0f;
    const float capH = 28.0f;
    const float capY = sliderPos - capH * 0.5f;

    float capX = centerX - capW * 0.5f;
    if (isLow)
        capX = (centerX - 10.0f) - 6.0f - capW;
    else if (isHigh)
        capX = (centerX + 10.0f) + 6.0f;

    // Sombra del fader cap
    g.setColour (juce::Colour::fromRGBA (0, 0, 0, 215));
    g.fillRoundedRectangle (capX + 1.0f, capY + 3.0f, capW, capH, 4.0f);

    // Cuerpo metálico 3D
    juce::ColourGradient capGrad (juce::Colour::fromRGB (63, 63, 70), capX, capY,
                                  juce::Colour::fromRGB (24, 24, 27), capX, capY + capH, false);
    capGrad.addColour (0.5, juce::Colour::fromRGB (39, 39, 42));
    g.setGradientFill (capGrad);
    g.fillRoundedRectangle (capX, capY, capW, capH, 4.0f);

    // Borde metálico y brillo superior
    g.setColour (juce::Colour::fromRGB (113, 113, 122));
    g.drawRoundedRectangle (capX, capY, capW, capH, 4.0f, 1.0f);
    g.setColour (juce::Colour::fromRGBA (255, 255, 255, 75));
    g.drawLine (capX + 3.0f, capY + 1.0f, capX + capW - 3.0f, capY + 1.0f, 1.0f);

    // Flecha indicadora hacia el vúmetro (Low y High)
    if (isLow)
    {
        juce::Path arrow;
        arrow.addTriangle (capX + capW, sliderPos - 4.0f,
                           capX + capW, sliderPos + 4.0f,
                           capX + capW + 5.0f, sliderPos);
        g.setColour (juce::Colour::fromRGB (113, 113, 122));
        g.fillPath (arrow);
    }
    else if (isHigh)
    {
        juce::Path arrow;
        arrow.addTriangle (capX, sliderPos - 4.0f,
                           capX, sliderPos + 4.0f,
                           capX - 5.0f, sliderPos);
        g.setColour (juce::Colour::fromRGB (113, 113, 122));
        g.fillPath (arrow);
    }

    // Pantalla digital empotrada dentro del fader
    const float screenW = isOutput ? 56.0f : 40.0f;
    const float screenH = 20.0f;
    const float screenX = capX + (capW - screenW) * 0.5f;
    const float screenY = capY + (capH - screenH) * 0.5f;

    g.setColour (juce::Colour::fromRGB (0, 0, 0));
    g.fillRoundedRectangle (screenX, screenY, screenW, screenH, 2.0f);
    g.setColour (juce::Colour::fromRGB (63, 63, 70));
    g.drawRoundedRectangle (screenX, screenY, screenW, screenH, 2.0f, 1.0f);

    // Valor numérico dentro del fader
    g.setColour (juce::Colour::fromRGB (244, 244, 245));
    g.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::bold));
    g.drawText (juce::String (slider.getValue(), 1),
                (int) screenX, (int) screenY, (int) screenW, (int) screenH,
                juce::Justification::centred, false);
}

UpwardCompressorAudioProcessorEditor::UpwardCompressorAudioProcessorEditor (UpwardCompressorAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (780, 580);

    auto setup = [this] (juce::Slider& s, const juce::String& compId)
    {
        s.setComponentID (compId);
        s.setSliderStyle (juce::Slider::LinearVertical);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setDoubleClickReturnValue (true, 0.0);
        s.setLookAndFeel (&customLookAndFeel);
        addAndMakeVisible (s);
    };

    setup (lowSlider,    "low");
    setup (highSlider,   "high");
    setup (outputSlider, "output");

    lowAttachment    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "lowLevel",   lowSlider);
    highAttachment   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "highLevel",  highSlider);
    outputAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "outputGain", outputSlider);

    startTimerHz (60);
}

UpwardCompressorAudioProcessorEditor::~UpwardCompressorAudioProcessorEditor()
{
    stopTimer();
    lowSlider.setLookAndFeel (nullptr);
    highSlider.setLookAndFeel (nullptr);
    outputSlider.setLookAndFeel (nullptr);
}

void UpwardCompressorAudioProcessorEditor::timerCallback()
{
    currentLowMeter  = std::max (audioProcessor.meterLowBoost.load(),  currentLowMeter  * 0.92f);
    currentHighMeter = std::min (audioProcessor.meterHighAtten.load(), currentHighMeter * 0.90f);
    currentPeakL     = std::max (audioProcessor.meterPeakL.load(),     currentPeakL     * 0.88f);
    currentPeakR     = std::max (audioProcessor.meterPeakR.load(),     currentPeakR     * 0.88f);
    repaint();
}

void UpwardCompressorAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Chasis principal
    juce::ColourGradient chassisGrad (juce::Colour::fromRGB (28, 30, 34), 0.0f, 0.0f,
                                      juce::Colour::fromRGB (14, 15, 17), 0.0f, (float) getHeight(), false);
    chassisGrad.addColour (0.5, juce::Colour::fromRGB (20, 21, 24));
    g.setGradientFill (chassisGrad);
    g.fillAll();

    g.setColour (juce::Colour::fromRGBA (255, 255, 255, 22));
    g.drawRect (0, 0, getWidth(), getHeight(), 1);

    // =========================================================================
    // MÓDULO IZQUILEVEL + HIGH LEVEL (x=20, y=20, w=440, h=435)
    // =========================================================================
    juce::ColourGradient leftPanelGrad (juce::Colour::fromRGB (31, 33, 38), 20.0f, 20.0f,
    juce::ColourGradient leftPanelGrad (juce::Colour::fromRGB (31, 33, 38), 20.0f, 20.0f,
                                        juce::Colour::fromRGB (18, 19, 22), 20.0f, 455.0f, false);
    g.setGradientFill (leftPanelGrad);
    g.fillRoundedRectangle (20.0f, 20.0f, 440.0f, 435.0f, 12.0f);

    g.setColour (juce::Colour::fromRGBA (255, 255, 255, 20));
    g.drawRoundedRectangle (20.0f, 20.0f, 440.0f, 435.0f, 12.0f, 1.0f);

    // Títulos de sección
    juce::Font headerFont (juce::Font::getDefaultSansSerifFontName(), 12.0f, juce::Font::bold);
    headerFont.setExtraKerningFactor (0.20f);
    g.setFont (headerFont);
    g.setColour (juce::Colour::fromRGB (228, 228, 231));
    g.drawText ("LOW LEVEL",  20,  34, 220, 18, juce::Justification::centred, false);
    g.drawText ("HIGH LEVEL", 240, 34, 220, 18, juce::Justification::centred, false);

    const float tY = 66.0f;
    const float tH = 300.0f;
    const float innerH = tH - 4.0f;

    // Track Low Level (centro X = 130)
    g.setColour (juce::Colour::fromRGB (9, 9, 11));
    g.fillRoundedRectangle (120.0f, tY, 20.0f, tH, 3.0f);
    g.setColour (juce::Colour::fromRGB (39, 39, 42));
    g.drawRoundedRectangle (120.0f, tY, 20.0f, tH, 3.0f, 1.0f);

    const float lH = std::min (1.0f, std::max (0.0f, currentLowMeter / 48.0f)) * innerH;
    if (lH > 1.0f)
    {
        juce::ColourGradient lowMeterGrad (juce::Colour::fromRGB (253, 224, 71), 122.0f, tY + 2.0f + innerH - lH,
                                           juce::Colour::fromRGB (16, 185, 129), 122.0f, tY + 2.0f + innerH, false);
        lowMeterGrad.addColour (0.5, juce::Colour::fromRGB (163, 230, 53));
        g.setGradientFill (lowMeterGrad);
        g.fillRoundedRectangle (122.0f, tY + 2.0f + innerH - lH, 16.0f, lH, 2.0f);
    }

    // Track High Level (centro X = 350)
    g.setColour (juce::Colour::fromRGB (9, 9, 11));
    g.fillRoundedRectangle (340.0f, tY, 20.0f, tH, 3.0f);
    g.setColour (juce::Colour::fromRGB (39, 39, 42));
    g.drawRoundedRectangle (340.0f, tY, 20.0f, tH, 3.0f, 1.0f);

    const float hH = std::min (1.0f, std::max (0.0f, std::abs (currentHighMeter) / 48.0f)) * innerH;
    if (hH > 1.0f)
    {
        juce::ColourGradient highMeterGrad (juce::Colour::fromRGB (244, 63, 94), 342.0f, tY + 2.0f,
        juce::ColourGradient highMeterGrad (juce::Colour::fromRGB (244, 63, 94), 342.0f, tY + 2.0f,
                                            juce::Colour::fromRGB (153, 27, 27), 342.0f, tY + 2.0f + hH, false);
        g.setGradientFill (highMeterGrad);
        g.fillRoundedRectangle (342.0f, tY + 2.0f, 16.0f, hH, 2.0f);
    }

    // Escalas serigrafiadas Low Level (a la derecha del track)
    const float lowTicks[] = { 48.0f, 36.0f, 24.0f, 12.0f, 6.0f, 3.0f, 0.0f };
    g.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain));
    for (int i = 0; i < 7; ++i)
    {
        const float norm = (48.0f - lowTicks[i]) / 48.0f;
        const float yPos = tY + norm * tH;
        g.setColour (juce::Colour::fromRGB (161, 161, 170));
        g.fillRect (146.0f, yPos - 1.0f, 8.0f, 2.0f);
        g.setColour (juce::Colour::fromRGB (212, 212, 216));
        g.drawText (juce::String ((int) lowTicks[i]), 158, (int) yPos - 8, 30, 16, juce::Justification::left, false);
    }

    // Escalas serigrafiadas High Level (a la izquierda del track)
    const float highTicks[] = { 0.0f, -3.0f, -6.0f, -12.0f, -24.0f, -36.0f, -48.0f };
    for (int i = 0; i < 7; ++i)
    {
        const float norm = (0.0f - highTicks[i]) / 48.0f;
        const float yPos = tY + norm * tH;
        g.setColour (juce::Colour::fromRGB (161, 161, 170));
        g.fillRect (326.0f, yPos - 1.0f, 8.0f, 2.0f);
        g.setColour (juce::Colour::fromRGB (212, 212, 216));
        g.drawText (juce::String ((int) highTicks[i]), 290, (int) yPos - 8, 32, 16, juce::Justification::right, false);
    }
    g.fillRoundedRectangle (318.0f, 402.0f, 64.0f, 28.0f, 3.0f);
    g.setColour (juce::Colour::fromRGB (63, 63, 70));
    g.drawRoundedRectangle (98.0f, 402.0f, 64.0f, 28.0f, 3.0f, 1.0f);
    g.drawRoundedRectangle (318.0f, 402.0f, 64.0f, 28.0f, 3.0f, 1.0f);

    const float pLowVal = audioProcessor.apvts.getRawParameterValue ("lowLevel")->load();
    const juce::String highGrText = (currentHighMeter <= -0.05f) ? juce::String (currentHighMeter, 1) : "0.0";

    g.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::bold));
    g.setColour (juce::Colour::fromRGB (244, 244, 245));
    g.drawText (juce::String (pLowVal, 1), 98, 402, 64, 28, juce::Justification::centred, false);
    g.setColour (juce::Colour::fromRGB (253, 164, 175));
    g.drawText (highGrText, 318, 402, 64, 28, juce::Justification::centred, false);

    // =========================================================================
    // MÓDULO DERECHO: OUTPUT (x=480, y=20, w=280, h=435)
    // =========================================================================
    juce::ColourGradient rightPanelGrad (juce::Colour::fromRGB (28, 30, 35), 480.0f, 20.0f,
                                         juce::Colour::fromRGB (17, 18, 21), 480.0f, 455.0f, false);
    rightPanelGrad.addColour (0.5, juce::Colour::fromRGB (22, 23, 27));
    g.setGradientFill (rightPanelGrad);
    g.fillRoundedRectangle (480.0f, 20.0f, 280.0f, 435.0f, 12.0f);

    g.setColour (juce::Colour::fromRGBA (255, 255, 255, 20));
    g.drawRoundedRectangle (480.0f, 20.0f, 280.0f, 435.0f, 12.0f, 1.0f);

    // Indicadores rojos laterales del encabezado Output
    auto drawRedPill = [&g] (float px, float py)
    {
        juce::ColourGradient pillGrad (juce::Colour::fromRGB (69, 10, 10), px, py,
                                       juce::Colour::fromRGB (153, 27, 27), px + 16.0f, py, false);
        g.setGradientFill (pillGrad);
        g.fillRoundedRectangle (px, py, 16.0f, 8.0f, 4.0f);
        g.setColour (juce::Colour::fromRGBA (0, 0, 0, 210));
        g.drawRoundedRectangle (px, py, 16.0f, 8.0f, 4.0f, 1.0f);
    };
    drawRedPill (508.0f, 39.0f);
    drawRedPill (716.0f, 39.0f);

    g.setFont (headerFont);
    g.setColour (juce::Colour::fromRGB (228, 228, 231));
    g.drawText ("OUTPUT", 480, 34, 280, 18, juce::Justification::centred, false);
    g.fillRoundedRectangle (602.0f, tY, 14.0f, tH, 2.0f);
    g.fillRoundedRectangle (624.0f, tY, 14.0f, tH, 2.0f);
    g.setColour (juce::Colour::fromRGB (39, 39, 42));
    g.drawRoundedRectangle (602.0f, tY, 14.0f, tH, 2.0f, 1.0f);
    g.drawRoundedRectangle (624.0f, tY, 14.0f, tH, 2.0f, 1.0f);

    // Divisor central entre L y R
    g.setColour (juce::Colour::fromRGB (39, 39, 42));
    g.fillRect (619.0f, tY, 2.0f, tH);

    // Vúmetros estéreo L y R (ámbar)
    const float outInnerH = tH - 2.0f;
    const float pL = std::min (1.0f, std::max (0.0f, currentPeakL)) * outInnerH;
    const float pR = std::min (1.0f, std::max (0.0f, currentPeakR)) * outInnerH;

    if (pL > 1.0f)
    {
        juce::ColourGradient outMeterGrad (juce::Colour::fromRGB (253, 224, 71), 603.0f, tY + 1.0f + outInnerH - pL,
                                           juce::(217, 119, 6),  603.0f, tY + 1.0f + outInnerH, false);
        juce::ColourGradient outMeterGrad (juce::(253, 224, 71), 603.0f, tY + 1.0f + outInnerH - pL,
                                           juce::Colour::fromRGB (217, 119, 6),  603.0f, tY + 1.0f + outInnerH, false);
        g.fillRoundedRectangle (603.0f, tY + 1.0f + outInnerH - pL, 12.0f, pL, 1.5f);
    }

    if (pR > 1.0f)
    {
        juce::ColourGradient outMeterGrad (juce::Colour::fromRGB (253, 224, 71), 625.0f, tY + 1.0f + outInnerH - pR,
                                           juce::Colour::fromRGB (217, 119, 6),  625.0f, tY + 1.0f + outInnerH, false);
        outMeterGrad.addColour (0.5, juce::Colour::fromRGB (251, 191, 36));
        g.setGradientFill (outMeterGrad);
        g.fillRoundedRectangle (625.0f, tY + 1.0f + outInnerH - pR, 12.0f, pR, 1.5f);
    }

    // Escalas de Output (0, -3, -6, -12, -24, -36, -48, -60)
    const float outTicks[] = { 0.0f, -3.0f, -6.0f, -12.0f, -24.0f, -36.0f, -48.0f, -60.0f };
    g.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain));
    for (int i = 0; i < 8; ++i)
    {
        const float norm = (0.0f - outTicks[i]) / 60.0f;
        const float yPos = tY + norm * tH;
        g.setColour (juce::Colour::fromRGB (161, 161, 170));
        g.fillRect (570.0f, yPos - 1.0f, 8.0f, 2.0f);
        g.setColour (juce::Colour::fromRGB (212, 212, 216));
        g.drawText (juce::String ((int) outTicks[i]), 534, (int) yPos - 8, 32, 16, juce::Justification::right, false);
    }

    // Displays digitales inferiores de Output (L y R en dB)
    auto formatDb = [] (float peak) -> juce::String
    {
        if (peak <= 1.0e-4f)
            return "-inf";
        return juce::String (20.0f * std::log10 (peak), 1);
    };

    g.setColour (juce::Colour::fromRGB (0, 0, 0));
    g.fillRoundedRectangle (548.0f, 402.0f, 64.0f, 28.0f, 3.0f);
    g.fillRoundedRectangle (628.0f, 402.0f, 64.0f, 28.0f, 3.0f);
    g.setColour (juce::Colour::fromRGB (63, 63, 70));
    g.drawRoundedRectangle (548.0f, 402.0f, 64.0f, 28.0f, 3.0f, 1.0f);
    g.drawRoundedRectangle (628.0f, 402.0f, 64.0f, 28.0f, 3.0f, 1.0f);

    g.setColour (juce::Colour::fromRGB (253, 230, 138));
    g.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::bold));
    g.drawText (formatDb (currentPeakL), 548, 402, 64, 28, juce::Justification::centred, false);
    g.drawText (formatDb (currentPeakR), 628, 402, 64, 28, juce::Justification::centred, false);

    // =========================================================================
    // PIE DE PÁGINA / BRANDING
    // =========================================================================
    const float midX = getWidth() * 0.5f;

    juce::Font logoFont (juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::bold);
    logoFont.setExtraKerningFactor (0.30f);
    g.setFont (logoFont);
    g.setColour (juce::Colour::fromRGB (228, 228, 231));
    g.drawText ("A | R", 0, 472, getWidth(), 20, juce::Justification::centred, false);

    juce::ColourGradient divGrad1 (juce::Colour::fromRGBA (82, 82, 91, 255), midX, 496.0f,
                                  juce::Colour::fromRGBA (82, 82, 91, 0),   midX + 96.0f, 496.0f, true);
    g.setGradientFill (divGrad1);
    g.fillRect ((int) (midX - 96.0f), 496, 192, 1);

    juce::Font titleFont (juce::Font::getDefaultSansSerifFontName(), 12.0f, juce::Font::bold);
    titleFont.setExtraKerningFactor (0.22f);
    g.setFont (titleFont);
    g.setColour (juce::Colour::fromRGB (161, 161, 170));
    g.drawText ("UPWARD COMPRESSOR", 0, 503, getWidth(), 18, juce::Justification::centred, false);

    juce::ColourGradient divGrad2 (juce::Colour::fromRGBA (63, 63, 70, 255), midX, 526.0f,
                                  juce::Colour::fromRGBA (63, 63, 70, 0),   midX + 72.0f, 526.0f, true);
    g.setGradientFill (divGrad2);
    g.fillRect ((int) (midX - 72.0f), 526, 144, 1);

    juce::Font subFont (juce::Font::getDefaultMonospacedFontName(), 10.5f, juce::Font::plain);
    juce::Font subFont (juce::Font::getDefaultMonospacedFontName(), 10.5f, juce::Font::plain);
    subFont.setExtraKerningFactor (0.22f);
    g.setFont (subFont);
    g.setColour (juce::Colour::fromRGB (113, 113, 122));
    g.drawText ("Sonart.db", 0, 533, getWidth(), 18, juce::Justification::centred, false);
}
{
    lowSlider.setBounds    (60,  54, 140, 324);
    highSlider.setBounds   (280, 54, 140, 324);
    outputSlider.setBounds (576, 54,  88, 324);
}
