#include "WidgetKit.h"
#include "TEWLabel.h"
#include <algorithm>
#include <string>

namespace {
    constexpr int32_t TrackImage = 1593835585;
    constexpr int32_t KnobImage = 1593835568;
    constexpr int16_t TrackHeight = 11;
    constexpr int16_t TrackCap = 10;
    constexpr int16_t KnobSize = 15;
    constexpr int16_t ValueGap = 6;

    void AddChild(TLBSWidget* Parent, TLBSWidget* Child) {
        Child->parent = Parent;
        Parent->childrenList->push_back(Child);
    }

    void Place(TLBSWidget* Widget, const int16_t X, const int16_t Y, const int16_t Width, const int16_t Height) {
        const Rect Wanted{X, Y, static_cast<int16_t>(X + Width), static_cast<int16_t>(Y + Height)};
        if (Widget->rect.left != Wanted.left || Widget->rect.top != Wanted.top || Widget->rect.right != Wanted.right ||
            Widget->rect.bottom != Wanted.bottom) {
            Widget->rect = Wanted;
        }
    }

    void SetImage(TEWControlWidget* Widget, const int32_t Image, std::initializer_list<AtlasFrame> Frames) {
        delete[] Widget->imageData.atlasFrames;
        Widget->imageData.imageName = Image;
        Widget->imageData.imageWidth = 512;
        Widget->imageData.imageHeight = 512;
        Widget->imageData.frameCount = static_cast<int16_t>(Frames.size());
        Widget->imageData.atlasFrames = new AtlasFrame[Frames.size()];
        std::copy(Frames.begin(), Frames.end(), Widget->imageData.atlasFrames);
        Widget->currentImage = 0;
    }

    bool ShownOnScreen(const TLBSWidget* Widget) {
        for (const TLBSWidget* At = Widget; At; At = At->parent) {
            if (!At->isVisible) return false;
        }
        return true;
    }
}

namespace WidgetKit {
    Slider* Slider::Create(const ModHost* Host, const Desc& Desc) {
        auto* Self = new Slider();
        Self->Settings = Desc;
        Self->Settings.Max = std::max(Desc.Max, Desc.Min + 1);
        Self->Settings.Step = std::max(1, Desc.Step);
        Self->Root = Widget::Create<TLBSWidget>(Host);
        Self->Track = Widget::Create<TEWCustomPanelWidget>(Host);
        Self->Knob = Widget::Create<TEWControlWidget>(Host);
        Self->Hit = Widget::Create<TEWGraphicButtonWidget>(Host);
        if (Desc.ValueWidth > 0) Self->ValueLabel = Widget::Create<TEWLabel>(Host);
        if (!Self->Root || !Self->Track || !Self->Knob || !Self->Hit || (Desc.ValueWidth > 0 && !Self->ValueLabel)) {
            delete Self;
            return nullptr;
        }
        const int16_t Width = Desc.Width;
        const int16_t ValueSpace = Desc.ValueWidth > 0 ? static_cast<int16_t>(ValueGap + Desc.ValueWidth) : 0;
        Place(Self->Root, Desc.X, Desc.Y, static_cast<int16_t>(Width + ValueSpace), KnobSize);

        SetImage(Self->Track, TrackImage, {{244, 452, 27, 11}, {271, 452, 10, 11}, {234, 452, 10, 11}});
        Self->Track->drawMode = 4;
        Self->Track->sliceCount = 1;
        Self->Track->nineSliceInfo = {static_cast<uint16_t>(Width - 2 * TrackCap), TrackHeight, static_cast<uint16_t>(Width - TrackCap),
                                      TrackHeight, TrackCap, 0, TrackCap, 0};
        Place(Self->Track, 0, (KnobSize - TrackHeight) / 2, Width, TrackHeight);
        AddChild(Self->Root, Self->Track);

        SetImage(Self->Knob, KnobImage, {{125, 260, 20, 20}});
        AddChild(Self->Root, Self->Knob);

        SetImage(Self->Hit, TrackImage, {{0, 0, 1, 1}, {0, 0, 1, 1}, {0, 0, 1, 1}});
        Self->Hit->drawMode = 0;
        Self->Hit->color = Color(0, 255, 255, 255);
        Place(Self->Hit, 0, 0, Width, KnobSize);
        AddChild(Self->Root, Self->Hit);

        if (Self->ValueLabel) {
            Self->ValueLabel->rect = {static_cast<int16_t>(Width + ValueGap), 0, static_cast<int16_t>(Width + ValueSpace), 30};
            Self->ValueLabel->textAlignment = 1;
            Self->ValueLabel->pxPerLine = Desc.ValueWidth;
            AddChild(Self->Root, Self->ValueLabel);
        }
        Self->Shown = Desc.Value ? *Desc.Value : Desc.Min;
        Self->Shown = std::clamp(Self->Shown, Self->Settings.Min, Self->Settings.Max);
        Self->LayOut();
        return Self;
    }

    void Slider::SetValue(const int Value) {
        const int Clamped = std::clamp(Value, Settings.Min, Settings.Max);
        if (Settings.Value) *Settings.Value = Clamped;
        if (Clamped == Shown) return;
        Shown = Clamped;
        LayOut();
    }

    void Slider::LayOut() {
        const int Range = Settings.Max - Settings.Min;
        const int Travel = Settings.Width - KnobSize;
        const auto X = static_cast<int16_t>((Shown - Settings.Min) * Travel / Range);
        Place(Knob, X, 0, KnobSize, KnobSize);
        if (ValueLabel) {
            std::wstring Text = std::to_wstring(Shown);
            if (Settings.Suffix) Text += Settings.Suffix;
            ValueLabel->SetText(Text.c_str());
        }
    }

    int Slider::ValueAt(const int32_t MouseX) const {
        int32_t Left = 0;
        for (const TLBSWidget* Widget = Root; Widget; Widget = Widget->parent) Left += Widget->rect.left;
        const int Travel = Settings.Width - KnobSize;
        const int Along = std::clamp(MouseX - Left - KnobSize / 2, 0, Travel);
        const int Raw = Settings.Min + (Along * (Settings.Max - Settings.Min) + Travel / 2) / Travel;
        const int Stepped = Settings.Min + (Raw - Settings.Min + Settings.Step / 2) / Settings.Step * Settings.Step;
        return std::clamp(Stepped, Settings.Min, Settings.Max);
    }

    void Slider::Change(const int Value) {
        const int Clamped = std::clamp(Value, Settings.Min, Settings.Max);
        if (Clamped == Shown) return;
        Shown = Clamped;
        if (Settings.Value) *Settings.Value = Clamped;
        LayOut();
        if (Settings.OnChange) Settings.OnChange(Settings.Argument, Clamped);
    }

    void Slider::Tick(const TickContext& Context) {
        if (!Root || !ShownOnScreen(Root)) {
            Dragging = false;
            return;
        }
        if (Settings.Value && *Settings.Value != Shown) {
            Shown = std::clamp(*Settings.Value, Settings.Min, Settings.Max);
            LayOut();
        }
        const bool Down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        if (!Dragging && Hit->hovered && Down && !WasDown) Dragging = true;
        if (Dragging && !Down) Dragging = false;
        WasDown = Down;
        if (Dragging) Change(ValueAt(Context.mouseX));
        if (Context.mouseWheel != 0 && Hit->hovered && !Dragging) {
            Change(Shown + (Context.mouseWheel > 0 ? Settings.Step : -Settings.Step));
        }
    }
}
