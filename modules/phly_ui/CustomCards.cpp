#include "CustomCards.h"

#include <map>

#include "Eq8Module.h"
#include "Eq8Panel.h"

namespace
{
    //==========================================================================
    /** Panel <-> rack slotu köprüsü (uid ile; gerçek birimler). */
    class SlotParamAccess final : public phly::ui::PhlyParamAccess
    {
    public:
        SlotParamAccess (phly::ui::FxRackHost& processorToUse, int uidToUse)
            : processor (processorToUse), uid (uidToUse) {}

        float get (int index) const override
        {
            const auto address = processor.findSlot (uid);
            return address.isValid() ? processor.getSlotParamValue (address.band, address.slot, index) : 0.0f;
        }

        void set (int index, float value) override
        {
            const auto address = processor.findSlot (uid);

            if (address.isValid())
                processor.setSlotParamValue (address.band, address.slot, index, value);
        }

        void beginGesture() override { processor.beginEditGesture(); }
        void endGesture() override   { processor.endEditGesture(); }

    private:
        phly::ui::FxRackHost& processor;
        const int uid;
    };

    /** Kart yeniden kurulduğunda (yapı değişimi, geri alma) seçili bant
        korunsun: yalnızca görünüm durumu, uid başına. */
    std::map<int, int>& selectedBands()
    {
        static std::map<int, int> map;
        return map;
    }
}

//==============================================================================
std::unique_ptr<juce::Component> createCustomCardBody (phly::ui::FxRackHost& processor,
                                                       int slotUid,
                                                       const juce::String& typeId)
{
    if (typeId == phly::core::Eq8Module::getStaticType().typeId)
    {
        auto panel = std::make_unique<phly::ui::Eq8Panel> (std::make_unique<SlotParamAccess> (processor, slotUid));
        panel->getSampleRate = [&processor] { return processor.getPreparedSampleRate(); };

        if (const auto it = selectedBands().find (slotUid); it != selectedBands().end())
            panel->setSelectedBand (it->second);

        panel->onSelectionChanged = [slotUid] (int band) { selectedBands()[slotUid] = band; };
        return panel;
    }

    return nullptr;
}
