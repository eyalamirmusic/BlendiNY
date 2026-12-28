#pragma once

#include <blendiny/SoundOutput/ClipCatalogue.h>
#include <blendiny/SoundOutput/Speakers.h>

#include <eacp/UI/UI.h>

namespace SoundBoard
{
// The list of clips. Clicking a row plays its clip, or turns its loop on or off.
class Board final
    : public eacp::UI::Component
    , eacp::UI::ListBoxModel
{
public:
    Board();

    void resized() override;
    bool keyDown(const eacp::UI::KeyEvent& event) override;

private:
    struct Row
    {
        blendiny::SoundOutput::NamedClip clip;
        blendiny::Sound::VoiceHandle voice;
    };

    int getNumRows() override;
    void paintRow(eacp::UI::Graphics& g,
                  int index,
                  const eacp::UI::Rect& rowBounds,
                  bool selected) override;
    void rowClicked(int index, const eacp::UI::MouseEvent& event) override;

    bool isPlaying(const Row& row);
    void trigger(int index);
    void stopAll();
    void select(int index);

    void setDefaults();
    void controlsChanged();
    float getVolume() const;
    float getPan() const;
    float getSpeed() const;

    void refresh();

    blendiny::SoundOutput::Speakers speakers;
    eacp::Vector<Row> rows;

    eacp::UI::Label status;
    eacp::UI::Label help;
    eacp::UI::ListBox list;

    eacp::UI::Label volumeLabel;
    eacp::UI::Label panLabel;
    eacp::UI::Label speedLabel;
    eacp::UI::Slider volume;
    eacp::UI::Slider pan;
    eacp::UI::Slider speed;
    eacp::UI::Button resetButton {"Reset"};
    eacp::UI::Button stopButton {"Stop all"};

    eacp::Threads::Timer refreshTimer;
};
} // namespace SoundBoard
