#pragma once
#include "Processor.h"
class UGCEditor final : public juce::AudioProcessorEditor
{
  public:
    explicit UGCEditor(UGCProcessor &);
    ~UGCEditor() override;
    void resized() override;
    void selectSlot(int);

  private:
    struct Impl;
    std::unique_ptr<Impl> ui;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UGCEditor)
};
