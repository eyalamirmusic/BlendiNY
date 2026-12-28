#include "Board.h"

#include <eacp/Core/Utils/Strings.h>

#include <algorithm>
#include <cmath>

namespace SoundBoard
{
using namespace eacp;
namespace Sound = blendiny::Sound;

namespace
{
constexpr auto padding = 12.f;
constexpr auto lineHeight = 24.f;
constexpr auto labelWidth = 130.f;
constexpr auto buttonWidth = 90.f;
constexpr auto stopFadeSeconds = 0.03f;

constexpr auto defaultVolume = 0.7f;
constexpr auto sliderCentre = 0.5f;
constexpr auto keyStep = 0.05f;

// How far the speed goes up or down from the clip's own.
constexpr auto speedRangeInOctaves = 2.f;

void nudge(UI::Slider& slider, float amount)
{
    slider.setValue(std::clamp(slider.getValue() + amount, 0.f, 1.f), true);
}
} // namespace

Board::Board()
    : refreshTimer([this] { refresh(); }, Time::MS {100})
{
    for (auto& clip: blendiny::SoundOutput::makeClipCatalogue())
        rows.add({clip, {}});

    help.setText("Up/Down: choose   Space: play, or loop on/off   Left/Right: pan   "
                 "-/=: volume   [/]: speed   Escape: stop all");
    help.setThemeColour(UI::ThemeKeys::dimText);

    list.setModel(this);
    list.setSelectedRow(0);

    for (auto* slider: {&volume, &pan, &speed})
        slider->onValueChange = [this](float) { controlsChanged(); };

    resetButton.onClick = [this] { setDefaults(); };
    stopButton.onClick = [this] { stopAll(); };

    addChildren({status, help, list, volumeLabel, volume, panLabel, pan});
    addChildren({speedLabel, speed, resetButton, stopButton});

    setWantsKeyboardFocus(true);
    setDefaults();
    refresh();
}

void Board::resized()
{
    auto area = getLocalBounds().inset(padding);
    status.setBounds(area.removeFromTop(lineHeight));
    help.setBounds(area.removeFromTop(lineHeight));

    auto buttons = area.removeFromBottom(lineHeight);
    resetButton.setBounds(buttons.removeFromLeft(buttonWidth));
    buttons.removeFromLeft(padding);
    stopButton.setBounds(buttons.removeFromLeft(buttonWidth));
    area.removeFromBottom(padding);

    auto placeSlider = [&area](UI::Label& label, UI::Slider& slider)
    {
        auto line = area.removeFromBottom(lineHeight);
        label.setBounds(line.removeFromLeft(labelWidth));
        slider.setBounds(line);
        area.removeFromBottom(padding * 0.5f);
    };

    placeSlider(speedLabel, speed);
    placeSlider(panLabel, pan);
    placeSlider(volumeLabel, volume);

    list.setBounds(area);
}

bool Board::keyDown(const UI::KeyEvent& event)
{
    namespace Key = Graphics::KeyCode;

    if (event.modifiers.command || event.modifiers.control || event.modifiers.alt)
        return false;

    if (event.keyCode == Key::UpArrow)
        select(list.getSelectedRow() - 1);
    else if (event.keyCode == Key::DownArrow)
        select(list.getSelectedRow() + 1);
    else if (event.keyCode == Key::LeftArrow)
        nudge(pan, -keyStep);
    else if (event.keyCode == Key::RightArrow)
        nudge(pan, keyStep);
    else if (event.characters == "-")
        nudge(volume, -keyStep);
    else if (event.characters == "=" || event.characters == "+")
        nudge(volume, keyStep);
    else if (event.characters == "[")
        nudge(speed, -keyStep);
    else if (event.characters == "]")
        nudge(speed, keyStep);
    else if (event.keyCode == Key::Escape)
        stopAll();
    else if (event.keyCode == Key::Space || event.keyCode == Key::Return)
    {
        if (!event.isRepeat)
            trigger(list.getSelectedRow());
    }
    else
        return false;

    return true;
}

int Board::getNumRows()
{
    return rows.size();
}

void Board::paintRow(UI::Graphics& g,
                     int index,
                     const UI::Rect& rowBounds,
                     bool selected)
{
    const auto& theme = getHostTheme();
    const auto& row = rows[index];

    if (selected)
    {
        g.setColour(theme.get(UI::ThemeKeys::accentDim));
        g.fillRect(rowBounds);
    }

    auto area = rowBounds.inset(padding, 0.f);
    auto state = isPlaying(row) ? "playing" : row.clip.looping ? "loop" : "";

    g.setColour(theme.get(UI::ThemeKeys::text));
    g.drawText(row.clip.name, area);
    g.drawText(state, area, UI::Justification::Centred);

    g.setColour(theme.get(UI::ThemeKeys::dimText));
    g.drawText(Strings::format("{:.2f} s", row.clip.getSeconds()),
               area,
               UI::Justification::Right);
}

void Board::rowClicked(int index, const UI::MouseEvent&)
{
    trigger(index);
}

bool Board::isPlaying(const Row& row)
{
    return speakers.getMixer().isPlaying(row.voice);
}

void Board::trigger(int index)
{
    if (index < 0 || index >= rows.size())
        return;

    auto& row = rows[index];
    auto& mixer = speakers.getMixer();

    if (row.clip.looping && isPlaying(row))
        mixer.stop(row.voice, stopFadeSeconds);
    else
        row.voice = mixer.start(row.clip.clip,
                                {.gain = getVolume() * row.clip.fullGain,
                                 .pan = getPan(),
                                 .speed = getSpeed(),
                                 .looping = row.clip.looping});

    list.repaint();
}

void Board::stopAll()
{
    for (const auto& row: rows)
        speakers.getMixer().stop(row.voice, stopFadeSeconds);

    list.repaint();
}

void Board::select(int index)
{
    auto row = std::clamp(index, 0, rows.size() - 1);
    list.setSelectedRow(row);
    list.scrollToRow(row);
}

void Board::setDefaults()
{
    volume.setValue(defaultVolume);
    pan.setValue(sliderCentre);
    speed.setValue(sliderCentre);
    controlsChanged();
}

void Board::controlsChanged()
{
    volumeLabel.setText(Strings::format("Volume {:.2f}", getVolume()));
    panLabel.setText(Strings::format("Pan {:+.2f}", getPan()));
    speedLabel.setText(Strings::format("Speed {:.2f}", getSpeed()));

    for (const auto& row: rows)
        speakers.getMixer().setTargets(row.voice,
                                       {.gain = getVolume() * row.clip.fullGain,
                                        .pan = getPan(),
                                        .speed = getSpeed()});
}

float Board::getVolume() const
{
    return volume.getValue();
}

float Board::getPan() const
{
    return 2.f * pan.getValue() - 1.f;
}

float Board::getSpeed() const
{
    return std::exp2(2.f * speedRangeInOctaves * (speed.getValue() - sliderCentre));
}

void Board::refresh()
{
    status.setText(speakers.hasDevice()
                       ? Strings::format("{} clips, playing through {} at {} Hz",
                                         rows.size(),
                                         speakers.getDeviceName(),
                                         speakers.getSampleRate())
                       : Strings::format("{} clips, no sound output", rows.size()));
    list.repaint();
}
} // namespace SoundBoard
