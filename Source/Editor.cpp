#include "Processor.h"

namespace
{
const juce::Colour background{0xff191c1b};
const juce::Colour panel{0xff242928};
const juce::Colour gold{0xffe6b461};
const juce::Colour cream{0xfff3ead6};

class KnightEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit KnightEditor(WrapProcessor& processor)
        : AudioProcessorEditor(processor), wrap(processor)
    {
        addAndMakeVisible(viewport);
        viewport.setScrollBarsShown(true, true);
        configure(locate, "Locate Knightcat...", [this] { locatePlugin(); });
        for (int i = 0; i < WrapProcessor::slotCount; ++i)
        {
            const auto letter = juce::String::charToString(static_cast<juce::juce_wchar>('A' + i));
            configure(saveButtons[i], "Save " + letter, [this, i] { wrap.save(i); });
            configure(slotButtons[i], letter, [this, i] { wrap.recall(i); });
            configure(learnButtons[i], "Learn " + letter, [this, i] { wrap.learn(i); });
            configure(blindButtons[i], juce::String(i + 1), [this, i] { wrap.chooseBlind(i); refresh(); });
        }
        configure(finish, "Finish Learning", [this] { wrap.finish(); });
        configure(match, "LUFS Match", [this] { wrap.toggleMatching(); });
        configure(original, "Listen to Original", [this] { wrap.toggleOriginal(); });
        configure(blind, "Blind Compare", [this] { wrap.beginBlind(); refresh(); });
        configure(reveal, "Reveal", [this] { wrap.reveal(); refresh(); });
        for (auto* label : { &title, &levels, &status, &empty })
        {
            addAndMakeVisible(*label);
            label->setColour(juce::Label::textColourId, cream);
        }
        title.setText("YodoKnightCopyCat", juce::dontSendNotification);
        title.setFont(juce::FontOptions(21.0f));
        status.setJustificationType(juce::Justification::topLeft);
        empty.setText("Install Knightcat VST3 or locate its bundle.", juce::dontSendNotification);
        empty.setJustificationType(juce::Justification::centred);
        setResizable(true, true);
        setResizeLimits(600, 450, 3000, 2000);
        setSize(1060, 620);
        refresh();
        startTimerHz(15);
    }

    ~KnightEditor() override
    {
        stopTimer();
        closeNativeEditor();
    }

    void paint(juce::Graphics& graphics) override
    {
        graphics.fillAll(background);
        if (blindCount == 0)
        {
            graphics.setColour(panel);
            graphics.fillRect(getLocalBounds().removeFromRight(sidebarWidth));
        }
    }

    void resized() override
    {
        auto body = getLocalBounds();
        auto sidebar = body.removeFromRight(sidebarWidth).reduced(16);
        viewport.setBounds(body);
        empty.setBounds(body);

        title.setBounds(sidebar.removeFromTop(34));
        layoutRow(sidebar, locate);
        sidebar.removeFromTop(12);
        layoutSlotRow(sidebar, saveButtons);
        layoutSlotRow(sidebar, slotButtons);
        sidebar.removeFromTop(12);
        layoutSlotRow(sidebar, learnButtons);
        layoutRow(sidebar, finish);
        levels.setBounds(sidebar.removeFromTop(31));
        layoutRow(sidebar, match);
        layoutRow(sidebar, original);
        sidebar.removeFromTop(12);
        layoutRow(sidebar, blind);
        status.setBounds(sidebar);

        auto choices = getLocalBounds().withSizeKeepingCentre(blindCount * 84 + 112, 46);
        for (int i = 0; i < blindCount; ++i)
        {
            blindButtons[i].setBounds(choices.removeFromLeft(76));
            choices.removeFromLeft(8);
        }
        reveal.setBounds(choices);
    }

private:
    void configure(juce::TextButton& button, const juce::String& text, std::function<void()> action)
    {
        button.setButtonText(text);
        button.onClick = std::move(action);
        button.setColour(juce::TextButton::buttonColourId, panel);
        button.setColour(juce::TextButton::buttonOnColourId, gold);
        button.setColour(juce::TextButton::textColourOffId, cream);
        button.setColour(juce::TextButton::textColourOnId, background);
        addAndMakeVisible(button);
    }

    static void layoutRow(juce::Rectangle<int>& sidebar, juce::TextButton& left)
    {
        left.setBounds(sidebar.removeFromTop(34).withTrimmedBottom(5));
    }

    static void layoutSlotRow(juce::Rectangle<int>& sidebar,
                              std::array<juce::TextButton, WrapProcessor::slotCount>& buttons)
    {
        auto row = sidebar.removeFromTop(34).withTrimmedBottom(5);
        constexpr int gap = 6;
        const int width = (row.getWidth() - gap * (WrapProcessor::slotCount - 1)) / WrapProcessor::slotCount;
        for (auto& button : buttons)
        {
            button.setBounds(row.removeFromLeft(width));
            row.removeFromLeft(gap);
        }
    }

    void closeNativeEditor()
    {
        viewport.setViewedComponent(nullptr, false);
        if (native)
            nativeInstance->editorBeingDeleted(native.get());
        native.reset();
        nativeInstance.reset();
    }

    void timerCallback() override { refresh(); }

    void refresh()
    {
        const auto view = wrap.view();
        if (blindCount != view.blindCount)
        {
            blindCount = view.blindCount;
            resized();
            repaint();
        }
        auto instance = wrap.instance();
        // Preserve the hosted view while hidden. Some VST3s use view state
        // during preset recall.
        if (instance != nativeInstance && (nativeInstance || !view.blind))
        {
            closeNativeEditor();
            if (instance && !view.blind)
            {
                nativeInstance = std::move(instance);
                if (nativeInstance->hasEditor())
                    native.reset(nativeInstance->createEditorIfNeeded());
                if (!native)
                    native = std::make_unique<juce::GenericAudioProcessorEditor>(*nativeInstance);
                viewport.setViewedComponent(native.get(), false);
                setSize(juce::jlimit(820, 1650, native->getWidth() + sidebarWidth + 16),
                        juce::jlimit(480, 1000, native->getHeight() + 16));
            }
        }

        for (juce::Component* component : std::initializer_list<juce::Component*>{
                 &title, &locate, &finish, &levels, &match, &original, &blind, &status })
            component->setVisible(!view.blind);
        viewport.setVisible(!view.blind);
        empty.setVisible(!view.blind && !view.loaded);
        reveal.setVisible(view.blind);
        locate.setEnabled(!view.loading && !view.loaded);
        const bool ready = view.loaded && !view.loading;
        original.setEnabled(ready);
        int savedCount = 0;
        juce::StringArray readings;
        for (int i = 0; i < WrapProcessor::slotCount; ++i)
        {
            if (view.saved[i])
                ++savedCount;
            saveButtons[i].setVisible(!view.blind);
            slotButtons[i].setVisible(!view.blind);
            learnButtons[i].setVisible(!view.blind);
            blindButtons[i].setVisible(i < blindCount);
            saveButtons[i].setEnabled(ready);
            slotButtons[i].setEnabled(ready && view.saved[i]);
            learnButtons[i].setEnabled(ready && view.saved[i] && view.learning < 0);
            slotButtons[i].setToggleState(view.active == i, juce::dontSendNotification);
            blindButtons[i].setToggleState(view.blindChoice == i, juce::dontSendNotification);

            const auto letter = slotButtons[i].getButtonText();
            const auto& lufs = view.lufs[i];
            readings.add(letter + " " + (lufs ? juce::String(*lufs, 1) : juce::String("-")));
        }
        finish.setEnabled(view.learning >= 0);
        match.setEnabled(ready && savedCount >= 2);
        blind.setEnabled(ready && savedCount >= 2 && view.learning < 0);
        match.setToggleState(view.matching, juce::dontSendNotification);
        original.setToggleState(view.original, juce::dontSendNotification);
        original.setButtonText(view.original ? "Listening to Original" : "Listen to Original");
        levels.setText(readings.joinIntoString("    ") + " LUFS", juce::dontSendNotification);
        status.setText(view.status + (view.learning >= 0 ? "\n" + juce::String(view.seconds, 1) + " s measured" : ""),
                       juce::dontSendNotification);
    }

    void locatePlugin()
    {
        chooser = std::make_unique<juce::FileChooser>("Locate the Knightcat VST3 bundle",
            juce::File("/Library/Audio/Plug-Ins/VST3"), "*.vst3");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                             | juce::FileBrowserComponent::canSelectDirectories,
            [safe = juce::Component::SafePointer<KnightEditor>(this)](const juce::FileChooser& result)
            {
                if (safe && result.getResult() != juce::File{} && !safe->wrap.openKnightcat(result.getResult()))
                    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                        "Knightcat VST3 required", "Choose an installed Knightcat.vst3 bundle.");
            });
    }

    static constexpr int sidebarWidth = 250;
    WrapProcessor& wrap;
    int blindCount = 0;
    std::shared_ptr<juce::AudioPluginInstance> nativeInstance;
    std::unique_ptr<juce::AudioProcessorEditor> native;
    juce::Viewport viewport;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Label title, levels, status, empty;
    juce::TextButton locate, finish, match, original, blind, reveal;
    std::array<juce::TextButton, WrapProcessor::slotCount> saveButtons, slotButtons, learnButtons, blindButtons;
};
}

juce::AudioProcessorEditor* WrapProcessor::createEditor()
{
    return new KnightEditor(*this);
}
