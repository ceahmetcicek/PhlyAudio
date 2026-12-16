#include "PluginEditor.h"

#include <set>
#include <vector>

#include "Eq8Module.h"
#include "PhlyTheme.h"
#include "PluginProcessor.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int editorWidth  = 760; // referans tasarım ölçüsü
    constexpr int editorHeight = 500;

    /** Panel <-> APVTS köprüsü (gerçek birimler; DAW otomasyon jestleri). */
    class ApvtsParamAccess final : public PhlyParamAccess
    {
    public:
        explicit ApvtsParamAccess (juce::AudioProcessorValueTreeState& state)
        {
            for (const auto& descriptor : phly::core::Eq8Module::getStaticType().params)
                parameters.push_back (state.getParameter (descriptor.id));
        }

        float get (int index) const override
        {
            const auto* parameter = parameters[(size_t) index];
            return parameter != nullptr ? parameter->convertFrom0to1 (parameter->getValue()) : 0.0f;
        }

        void set (int index, float value) override
        {
            auto* parameter = parameters[(size_t) index];

            if (parameter == nullptr)
                return;

            // Jest dışındaki tekil yazım: kendi jestini aç/kapat.
            const bool standalone = gestureDepth == 0;

            if (standalone || touched.insert (index).second)
                parameter->beginChangeGesture();

            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));

            if (standalone)
                parameter->endChangeGesture();
        }

        void beginGesture() override
        {
            ++gestureDepth;
        }

        void endGesture() override
        {
            if (gestureDepth == 0 || --gestureDepth > 0)
                return;

            // Sürükleme bitti: dokunulan her parametrenin jestini kapat.
            for (const auto index : touched)
                if (auto* parameter = parameters[(size_t) index])
                    parameter->endChangeGesture();

            touched.clear();
        }

    private:
        std::vector<juce::RangedAudioParameter*> parameters;
        std::set<int> touched;
        int gestureDepth = 0;
    };
}

//==============================================================================
PhlyEQ8Editor::PhlyEQ8Editor (PhlyEQ8Processor& processorToControl)
    : PhlyEditorBase (processorToControl, editorWidth, editorHeight, JucePlugin_VersionString),
      processor (processorToControl),
      panel (std::make_unique<ApvtsParamAccess> (processorToControl.getParameters()))
{
    setPresetManager (processorToControl.getPresetManager()); // marka satırında preset çubuğu

    // Fikir üreteci: rastgele EQ eğrisi (çıkış kazancına dokunmaz).
    {
        auto bar = std::make_unique<phly::ui::RandomBar> (
            processorToControl.getParameters(),
            phly::core::Eq8Module::getStaticType(),
            "PhlyEQ8");

        randomBar = bar.get();
        setRandomBar (std::move (bar), phly::ui::RandomBar::preferredWidth);
    }

    panel.getSampleRate = [this] { return processor.getPreparedSampleRate(); };
    panel.setSpectrumSources (&processor.getInputTap(), &processor.getOutputTap());
    contentLayer().addAndMakeVisible (panel);

    layoutContent();
}

//==============================================================================
void PhlyEQ8Editor::paintContent (juce::Graphics& g)
{
    // Kısa kullanım ipucu (panel üstü, marka satırının altı).
    g.setColour (colTextMuted.withAlpha (0.8f));
    g.setFont (font (11.5f));
    g.drawText ("Drag a node - double-click to switch on/off or add - wheel = Q - right-click = type",
                20, 40, editorWidth - 40, 16, juce::Justification::centredLeft);
}

void PhlyEQ8Editor::layoutContent()
{
    panel.setBounds (20, 62, editorWidth - 40, editorHeight - 62 - 20);
}
