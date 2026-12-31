#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <functional>
#include <set>
#include <vector>

#include "GladvoxLookAndFeel.h"
#include "PluginHostManager.h"

namespace gladvox
{
/**
 * Modern Searchable VST3 Plugin Browser Popup (Flat Bento Minimal).
 * Features live search box, brand filter pills, scrollable list, and safe async rescan.
 */
class VstBrowserPopup : public juce::Component,
                        public juce::ListBoxModel
{
public:
    VstBrowserPopup(PluginHostManager& hostMgr,
                    const juce::String& slotTitle,
                    bool allowBuiltInGate,
                    std::function<void(const juce::PluginDescription&)> onLoadPlugin,
                    std::function<void()> onUseBuiltInGate)
        : host(hostMgr),
          titleText("SELECT VST3 PLUGIN  |  " + slotTitle),
          showBuiltInGate(allowBuiltInGate),
          loadCallback(std::move(onLoadPlugin)),
          builtInCallback(std::move(onUseBuiltInGate))
    {
        addAndMakeVisible(searchBox);
        searchBox.setTextToShowWhenEmpty("Search plugin or brand (e.g. pro, tune, ssl, soothe)...", theme::muted);
        searchBox.onTextChange = [this] { applyFilter(); };

        addAndMakeVisible(listBox);
        listBox.setModel(this);
        listBox.setRowHeight(42);
        listBox.setColour(juce::ListBox::backgroundColourId, theme::surface);

        addAndMakeVisible(statusLabel);
        statusLabel.setColour(juce::Label::textColourId, theme::muted);
        statusLabel.setFont(juce::Font(juce::FontOptions(12.0f)));

        addAndMakeVisible(rescanButton);
        rescanButton.setButtonText("RESCAN VST3 (SAFE)");
        rescanButton.setColour(juce::TextButton::buttonColourId, theme::card);
        rescanButton.onClick = [this] {
            rescanButton.setEnabled(false);
            juce::Component::SafePointer<VstBrowserPopup> safeThis(this);
            host.startSafeScanAsync([safeThis](const juce::String& msg, bool done) {
                if (safeThis == nullptr) return;
                safeThis->statusLabel.setText(msg, juce::dontSendNotification);
                if (done)
                {
                    safeThis->rescanButton.setEnabled(true);
                    safeThis->rebuildBrands();
                    safeThis->applyFilter();
                }
            });
        };

        addAndMakeVisible(builtInButton);
        builtInButton.setButtonText("USE BUILT-IN GATE");
        builtInButton.setColour(juce::TextButton::buttonColourId, theme::emerald.withAlpha(0.22f));
        builtInButton.setColour(juce::TextButton::textColourOffId, theme::emerald);
        builtInButton.setVisible(showBuiltInGate);
        builtInButton.onClick = [this] {
            if (builtInCallback) builtInCallback();
            if (auto* cb = findParentComponentOfClass<juce::CallOutBox>())
                cb->dismiss();
        };

        rebuildBrands();
        applyFilter();
        setSize(640, 480);
    }

    int getNumRows() override { return static_cast<int>(filtered.size()); }

    void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override
    {
        if (rowNumber < 0 || rowNumber >= static_cast<int>(filtered.size()))
            return;

        const auto& desc = filtered[static_cast<std::size_t>(rowNumber)];
        if (rowIsSelected)
        {
            g.setColour(theme::cyan.withAlpha(0.14f));
            g.fillRoundedRectangle(4.0f, 2.0f, static_cast<float>(width - 8), static_cast<float>(height - 4), 6.0f);
        }

        g.setColour(theme::text);
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText(desc.name, 14, 0, width - 220, height, juce::Justification::centredLeft, true);

        const juce::String brandBadge = desc.manufacturerName.isEmpty() ? "VST3" : desc.manufacturerName;
        juce::Rectangle<float> pill(static_cast<float>(width - 200), 10.0f, 126.0f, static_cast<float>(height - 20));
        g.setColour(theme::card);
        g.fillRoundedRectangle(pill, 5.0f);
        g.setColour(theme::muted);
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawText(brandBadge, pill.toNearestInt(), juce::Justification::centred, true);

        if (rowIsSelected)
        {
            juce::Rectangle<float> loadPill(static_cast<float>(width - 66), 9.0f, 54.0f, static_cast<float>(height - 18));
            g.setColour(theme::cyan);
            g.fillRoundedRectangle(loadPill, 5.0f);
            g.setColour(theme::bg);
            g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
            g.drawText("LOAD", loadPill.toNearestInt(), juce::Justification::centred);
        }

        g.setColour(theme::border);
        g.drawLine(12.0f, static_cast<float>(height - 1), static_cast<float>(width - 12), static_cast<float>(height - 1));
    }

    void listBoxItemClicked(int row, const juce::MouseEvent&) override
    {
        if (row >= 0 && row < static_cast<int>(filtered.size()))
        {
            if (loadCallback)
                loadCallback(filtered[static_cast<std::size_t>(row)]);
            if (auto* cb = findParentComponentOfClass<juce::CallOutBox>())
                cb->dismiss();
        }
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(theme::surface);
        g.setColour(theme::text);
        g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        g.drawText(titleText, 16, 12, getWidth() - 32, 24, juce::Justification::centredLeft);

        g.setColour(theme::border);
        g.drawLine(0.0f, 44.0f, static_cast<float>(getWidth()), 44.0f);
        g.drawLine(0.0f, static_cast<float>(getHeight() - 48), static_cast<float>(getWidth()), static_cast<float>(getHeight() - 48));
    }

    void resized() override
    {
        searchBox.setBounds(16, 56, getWidth() - 32, 34);

        int bx = 16;
        for (auto& b : brandButtons)
        {
            const int bw = juce::jmax(52, b->getButtonText().length() * 8 + 20);
            if (bx + bw > getWidth() - 16)
            {
                b->setVisible(false);
                continue;
            }
            b->setVisible(true);
            b->setBounds(bx, 100, bw, 26);
            bx += bw + 6;
        }

        listBox.setBounds(12, 136, getWidth() - 24, getHeight() - 190);

        statusLabel.setBounds(16, getHeight() - 40, 220, 28);
        rescanButton.setBounds(getWidth() - 178, getHeight() - 40, 162, 28);
        if (showBuiltInGate)
            builtInButton.setBounds(getWidth() - 332, getHeight() - 40, 146, 28);
    }

private:
    void rebuildBrands()
    {
        brandButtons.clear();
        std::set<juce::String> unique;
        for (const auto& d : host.getKnownPlugins().getTypes())
            if (d.manufacturerName.isNotEmpty())
                unique.insert(d.manufacturerName);

        std::vector<juce::String> list = { "ALL" };
        for (const auto& m : unique)
        {
            if (list.size() >= 8) break;
            list.push_back(m);
        }

        for (const auto& name : list)
        {
            auto btn = std::make_unique<juce::TextButton>(name);
            btn->setClickingTogglesState(true);
            btn->setToggleState(name == selectedBrand, juce::dontSendNotification);
            btn->setColour(juce::TextButton::buttonColourId, theme::card);
            btn->setColour(juce::TextButton::buttonOnColourId, theme::cyan.withAlpha(0.28f));
            btn->onClick = [this, name] {
                selectedBrand = name;
                for (auto& b : brandButtons)
                    b->setToggleState(b->getButtonText() == selectedBrand, juce::dontSendNotification);
                applyFilter();
            };
            addAndMakeVisible(*btn);
            brandButtons.push_back(std::move(btn));
        }
        resized();
    }

    void applyFilter()
    {
        filtered.clear();
        const auto q = searchBox.getText().trim().toLowerCase();
        for (const auto& d : host.getKnownPlugins().getTypes())
        {
            if (selectedBrand != "ALL" && d.manufacturerName != selectedBrand)
                continue;
            if (q.isNotEmpty() && !d.name.toLowerCase().contains(q)
                && !d.manufacturerName.toLowerCase().contains(q))
                continue;
            filtered.push_back(d);
        }
        listBox.updateContent();
        listBox.repaint();
        statusLabel.setText(juce::String(filtered.size()) + " / " + juce::String(host.getKnownPlugins().getNumTypes()) + " plugins cached",
                            juce::dontSendNotification);
    }

    PluginHostManager& host;
    juce::String titleText;
    bool showBuiltInGate = false;
    juce::String selectedBrand { "ALL" };
    std::function<void(const juce::PluginDescription&)> loadCallback;
    std::function<void()> builtInCallback;

    juce::TextEditor searchBox;
    std::vector<std::unique_ptr<juce::TextButton>> brandButtons;
    juce::ListBox listBox;
    juce::Label statusLabel;
    juce::TextButton rescanButton;
    juce::TextButton builtInButton;
    std::vector<juce::PluginDescription> filtered;
};

} // namespace gladvox
