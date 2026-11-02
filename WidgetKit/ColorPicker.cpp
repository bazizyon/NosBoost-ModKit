#include "WidgetKit.h"
#include "TEWLabel.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {
    constexpr int32_t FillImage = 1593835568;
    constexpr AtlasFrame WhitePixel{510, 1, 1, 1};
    constexpr int SheetWidth = 256;
    constexpr int SheetHeight = 64;
    constexpr AtlasFrame WhiteFade{0, 0, 64, 64};
    constexpr AtlasFrame BlackFade{64, 0, 64, 64};
    constexpr AtlasFrame HueStrip{128, 0, 128, 16};
    constexpr AtlasFrame RingFrame{128, 32, 11, 11};
    constexpr AtlasFrame NotchFrame{144, 32, 5, 20};

    constexpr uint16_t WindowWidth = 212;
    constexpr int16_t Pad = 16;
    constexpr int16_t CaptionTop = 40;
    constexpr int16_t FieldTop = 62;
    constexpr int16_t FieldWidth = 180;
    constexpr int16_t FieldHeight = 140;
    constexpr int16_t HueTop = FieldTop + FieldHeight + 8;
    constexpr int16_t HueHeight = 14;
    constexpr int16_t PreviewTop = HueTop + HueHeight + 10;
    constexpr int16_t PreviewWidth = 40;
    constexpr int16_t PreviewHeight = 20;
    constexpr int16_t PresetTop = PreviewTop + PreviewHeight + 10;
    constexpr int16_t PresetSize = 16;
    constexpr int16_t PresetGap = 2;
    constexpr uint16_t WindowHeight = PresetTop + PresetSize + 18;
    constexpr int MaxPresets = 10;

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

    void SetFrame(TEWControlWidget* Widget, const int32_t Image, const int16_t ImageWidth, const int16_t ImageHeight,
                  const AtlasFrame Frame) {
        delete[] Widget->imageData.atlasFrames;
        Widget->imageData.imageName = Image;
        Widget->imageData.imageWidth = ImageWidth;
        Widget->imageData.imageHeight = ImageHeight;
        Widget->imageData.frameCount = 1;
        Widget->imageData.atlasFrames = new AtlasFrame[1]{Frame};
        Widget->currentImage = 0;
    }

    Color ToColor(const uint32_t Argb) {
        return Color(static_cast<uint8_t>(Argb >> 24), static_cast<uint8_t>(Argb >> 16), static_cast<uint8_t>(Argb >> 8),
                     static_cast<uint8_t>(Argb));
    }

    void Tint(TEWControlWidget* Widget, const Color Wanted) {
        if (Widget->color.alpha != Wanted.alpha || Widget->color.red != Wanted.red || Widget->color.green != Wanted.green ||
            Widget->color.blue != Wanted.blue) {
            Widget->color = Wanted;
        }
    }

    void Show(TLBSWidget* Widget, const bool Visible) {
        if (Widget && Widget->isVisible != Visible) Widget->isVisible = Visible;
    }

    bool ShownOnScreen(const TLBSWidget* Widget) {
        for (const TLBSWidget* At = Widget; At; At = At->parent) {
            if (!At->isVisible) return false;
        }
        return true;
    }

    void ScreenOrigin(const TLBSWidget* Widget, int32_t& Left, int32_t& Top) {
        Left = 0;
        Top = 0;
        for (const TLBSWidget* At = Widget; At; At = At->parent) {
            Left += At->rect.left;
            Top += At->rect.top;
        }
    }

    TEWGraphicButtonWidget* MakeHitArea(const ModHost* Host, TLBSWidget* Parent, const int16_t X, const int16_t Y,
                                        const int16_t Width, const int16_t Height) {
        auto* Area = Widget::Create<TEWGraphicButtonWidget>(Host);
        if (!Area) return nullptr;
        delete[] Area->imageData.atlasFrames;
        Area->imageData.imageName = FillImage;
        Area->imageData.imageWidth = 512;
        Area->imageData.imageHeight = 512;
        Area->imageData.frameCount = 3;
        Area->imageData.atlasFrames = new AtlasFrame[3]{{279, 1, 1, 1}, {279, 1, 1, 1}, {279, 1, 1, 1}};
        Area->drawMode = 0;
        Area->color = Color(0, 255, 255, 255);
        Place(Area, X, Y, Width, Height);
        AddChild(Parent, Area);
        return Area;
    }

    TEWControlWidget* MakeFill(const ModHost* Host, TLBSWidget* Parent, const int16_t X, const int16_t Y, const int16_t Width,
                               const int16_t Height, const Color Fill) {
        auto* Widget = Widget::Create<TEWControlWidget>(Host);
        if (!Widget) return nullptr;
        Widget->isInteractable = false;
        SetFrame(Widget, FillImage, 512, 512, WhitePixel);
        Widget->color = Fill;
        Place(Widget, X, Y, Width, Height);
        AddChild(Parent, Widget);
        return Widget;
    }

    uint32_t Crc(const uint8_t* Data, const size_t Size, uint32_t Value = 0xFFFFFFFFu) {
        for (size_t i = 0; i < Size; i++) {
            Value ^= Data[i];
            for (int Bit = 0; Bit < 8; Bit++) Value = (Value >> 1) ^ (0xEDB88320u & (0u - (Value & 1u)));
        }
        return Value;
    }

    void PutBig(std::vector<uint8_t>& Out, const uint32_t Value) {
        for (int Shift = 24; Shift >= 0; Shift -= 8) Out.push_back(static_cast<uint8_t>(Value >> Shift));
    }

    void PutChunk(std::vector<uint8_t>& Out, const char* Type, const std::vector<uint8_t>& Data) {
        PutBig(Out, static_cast<uint32_t>(Data.size()));
        const size_t Start = Out.size();
        Out.insert(Out.end(), Type, Type + 4);
        Out.insert(Out.end(), Data.begin(), Data.end());
        PutBig(Out, Crc(Out.data() + Start, Out.size() - Start) ^ 0xFFFFFFFFu);
    }

    // Uncompressed (stored) deflate keeps the encoder tiny; the sheet is only 64 KB.
    std::vector<uint8_t> EncodePng(const std::vector<uint32_t>& Pixels, const int Width, const int Height) {
        std::vector<uint8_t> Raw;
        Raw.reserve(static_cast<size_t>(Height) * (Width * 4 + 1));
        for (int Y = 0; Y < Height; Y++) {
            Raw.push_back(0);
            for (int X = 0; X < Width; X++) {
                const uint32_t P = Pixels[static_cast<size_t>(Y) * Width + X];
                Raw.push_back(static_cast<uint8_t>(P >> 16));
                Raw.push_back(static_cast<uint8_t>(P >> 8));
                Raw.push_back(static_cast<uint8_t>(P));
                Raw.push_back(static_cast<uint8_t>(P >> 24));
            }
        }
        std::vector<uint8_t> Z{0x78, 0x01};
        for (size_t At = 0; At < Raw.size() || At == 0;) {
            const size_t Length = std::min<size_t>(65535, Raw.size() - At);
            const bool Last = At + Length >= Raw.size();
            Z.push_back(Last ? 1 : 0);
            Z.push_back(static_cast<uint8_t>(Length));
            Z.push_back(static_cast<uint8_t>(Length >> 8));
            Z.push_back(static_cast<uint8_t>(~Length));
            Z.push_back(static_cast<uint8_t>(~Length >> 8));
            Z.insert(Z.end(), Raw.begin() + static_cast<ptrdiff_t>(At), Raw.begin() + static_cast<ptrdiff_t>(At + Length));
            At += Length;
            if (Last) break;
        }
        uint32_t A = 1, B = 0;
        for (const uint8_t Byte : Raw) {
            A = (A + Byte) % 65521;
            B = (B + A) % 65521;
        }
        PutBig(Z, (B << 16) | A);

        std::vector<uint8_t> Out{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
        std::vector<uint8_t> Header;
        PutBig(Header, static_cast<uint32_t>(Width));
        PutBig(Header, static_cast<uint32_t>(Height));
        Header.insert(Header.end(), {8, 6, 0, 0, 0});
        PutChunk(Out, "IHDR", Header);
        PutChunk(Out, "IDAT", Z);
        PutChunk(Out, "IEND", {});
        return Out;
    }

    uint32_t FromHsv(const float Hue, const float Saturation, const float Value) {
        const float H = std::fmod(std::max(0.0f, Hue), 360.0f) / 60.0f;
        const float C = Value * Saturation;
        const float X = C * (1.0f - std::fabs(std::fmod(H, 2.0f) - 1.0f));
        float R = 0, G = 0, B = 0;
        switch (static_cast<int>(H)) {
            case 0: R = C; G = X; break;
            case 1: R = X; G = C; break;
            case 2: G = C; B = X; break;
            case 3: G = X; B = C; break;
            case 4: R = X; B = C; break;
            default: R = C; B = X; break;
        }
        const float M = Value - C;
        const auto Byte = [M](const float V) { return static_cast<uint32_t>(std::lround(std::clamp(V + M, 0.0f, 1.0f) * 255.0f)); };
        return 0xFF000000u | (Byte(R) << 16) | (Byte(G) << 8) | Byte(B);
    }

    void ToHsv(const uint32_t Argb, float& Hue, float& Saturation, float& Value) {
        const float R = static_cast<float>((Argb >> 16) & 0xFF) / 255.0f;
        const float G = static_cast<float>((Argb >> 8) & 0xFF) / 255.0f;
        const float B = static_cast<float>(Argb & 0xFF) / 255.0f;
        const float Max = std::max({R, G, B});
        const float Min = std::min({R, G, B});
        const float Delta = Max - Min;
        Value = Max;
        Saturation = Max > 0.0f ? Delta / Max : 0.0f;
        if (Delta <= 0.0f) return;
        if (Max == R) Hue = 60.0f * std::fmod((G - B) / Delta, 6.0f);
        else if (Max == G) Hue = 60.0f * ((B - R) / Delta + 2.0f);
        else Hue = 60.0f * ((R - G) / Delta + 4.0f);
        if (Hue < 0.0f) Hue += 360.0f;
    }

    std::vector<uint32_t> SheetPixels() {
        std::vector<uint32_t> Pixels(static_cast<size_t>(SheetWidth) * SheetHeight, 0);
        const auto At = [&Pixels](const int X, const int Y) -> uint32_t& { return Pixels[static_cast<size_t>(Y) * SheetWidth + X]; };
        for (int Y = 0; Y < 64; Y++) {
            for (int X = 0; X < 64; X++) {
                At(X, Y) = (static_cast<uint32_t>(255 - X * 255 / 63) << 24) | 0xFFFFFFu;
                At(64 + X, Y) = static_cast<uint32_t>(Y * 255 / 63) << 24;
            }
        }
        for (int X = 0; X < 128; X++) {
            const uint32_t Hue = FromHsv(static_cast<float>(X) * 360.0f / 128.0f, 1.0f, 1.0f);
            for (int Y = 0; Y < 16; Y++) At(128 + X, Y) = Hue;
        }
        for (int Y = 0; Y < 11; Y++) {
            for (int X = 0; X < 11; X++) {
                const float D = std::hypot(static_cast<float>(X) - 5.0f, static_cast<float>(Y) - 5.0f);
                if (D >= 3.0f && D < 4.2f) At(128 + X, 32 + Y) = 0xFFFFFFFFu;
                else if ((D >= 2.0f && D < 3.0f) || (D >= 4.2f && D < 5.4f)) At(128 + X, 32 + Y) = 0xFF000000u;
            }
        }
        for (int Y = 0; Y < 20; Y++) {
            for (int X = 0; X < 5; X++) At(144 + X, 32 + Y) = (X == 0 || X == 4) ? 0xFF000000u : 0xFFFFFFFFu;
        }
        return Pixels;
    }

    int32_t SheetId = 0;

    int32_t Sheet(const ModHost* Host) {
        if (SheetId || !Host || !Host->LoadUiImage) return SheetId;
        const std::vector<uint8_t> Png = EncodePng(SheetPixels(), SheetWidth, SheetHeight);
        uint16_t Width = 0, Height = 0;
        SheetId = Host->LoadUiImage(Png.data(), static_cast<uint32_t>(Png.size()), &Width, &Height);
        return SheetId;
    }

    TEWControlWidget* MakeSheetPiece(const ModHost* Host, TLBSWidget* Parent, const AtlasFrame Frame, const int16_t X, const int16_t Y,
                                     const int16_t Width, const int16_t Height) {
        auto* Widget = Widget::Create<TEWControlWidget>(Host);
        if (!Widget) return nullptr;
        Widget->isInteractable = false;
        SetFrame(Widget, Sheet(Host), SheetWidth, SheetHeight, Frame);
        Place(Widget, X, Y, Width, Height);
        AddChild(Parent, Widget);
        return Widget;
    }
}

namespace WidgetKit {
    ColorPicker* ColorPicker::Create(const ModHost* Host, const Desc& Desc) {
        if (!Sheet(Host)) return nullptr;
        auto* Self = new ColorPicker();
        Self->Host = Host;
        Self->Presets.assign(Desc.Presets.begin(), Desc.Presets.begin() + std::min<size_t>(Desc.Presets.size(), MaxPresets));
        const WindowDesc Window{WindowStyle::Plain, Desc.X, Desc.Y, WindowWidth, WindowHeight, L"Color", true};
        Self->Frame = CreateGameWindow(Host, Window);
        if (!Self->Frame) {
            delete Self;
            return nullptr;
        }
        CloseOnEscape(Host, Self->Frame);
        Self->Frame->isVisible = false;
        Self->Frame->isRestrictedToScreen = true;
        TEWCustomPanelWidget* W = Self->Frame;

        if ((Self->Caption = Widget::Create<TEWLabel>(Host))) {
            Self->Caption->rect = {Pad, CaptionTop, static_cast<int16_t>(WindowWidth - Pad), CaptionTop + 30};
            Self->Caption->textAlignment = 1;
            Self->Caption->pxPerLine = WindowWidth - 2 * Pad;
            AddChild(W, Self->Caption);
        }
        MakeFill(Host, W, Pad - 1, FieldTop - 1, FieldWidth + 2, FieldHeight + 2, Color(255, 0, 0, 0));
        Self->HueFill = MakeFill(Host, W, Pad, FieldTop, FieldWidth, FieldHeight, Color(255, 255, 0, 0));
        MakeSheetPiece(Host, W, WhiteFade, Pad, FieldTop, FieldWidth, FieldHeight);
        MakeSheetPiece(Host, W, BlackFade, Pad, FieldTop, FieldWidth, FieldHeight);
        Self->Ring = MakeSheetPiece(Host, W, RingFrame, Pad, FieldTop, 11, 11);
        Self->FieldHit = MakeHitArea(Host, W, Pad, FieldTop, FieldWidth, FieldHeight);

        MakeFill(Host, W, Pad - 1, HueTop - 1, FieldWidth + 2, HueHeight + 2, Color(255, 0, 0, 0));
        MakeSheetPiece(Host, W, HueStrip, Pad, HueTop, FieldWidth, HueHeight);
        Self->Notch = MakeSheetPiece(Host, W, NotchFrame, Pad, HueTop - 3, 5, HueHeight + 6);
        Self->HueHit = MakeHitArea(Host, W, Pad, static_cast<int16_t>(HueTop - 3), FieldWidth, HueHeight + 6);

        MakeFill(Host, W, Pad - 1, PreviewTop - 1, PreviewWidth + 2, PreviewHeight + 2, Color(255, 0, 0, 0));
        Self->Preview = MakeFill(Host, W, Pad, PreviewTop, PreviewWidth, PreviewHeight, Color(255, 255, 255, 255));
        if ((Self->Code = Widget::Create<TEWLabel>(Host))) {
            Self->Code->rect = {Pad + PreviewWidth + 8, PreviewTop + 3, static_cast<int16_t>(WindowWidth - Pad), PreviewTop + 33};
            Self->Code->textAlignment = 1;
            Self->Code->pxPerLine = WindowWidth - 2 * Pad - PreviewWidth - 8;
            AddChild(W, Self->Code);
        }

        for (size_t i = 0; i < Self->Presets.size(); i++) {
            const auto X = static_cast<int16_t>(Pad + static_cast<int>(i) * (PresetSize + PresetGap));
            MakeFill(Host, W, X, PresetTop, PresetSize, PresetSize, Color(255, 0, 0, 0));
            MakeFill(Host, W, static_cast<int16_t>(X + 1), PresetTop + 1, PresetSize - 2, PresetSize - 2, ToColor(Self->Presets[i]));
        }
        if (!Self->Presets.empty()) {
            const auto Width = static_cast<int16_t>(Self->Presets.size() * (PresetSize + PresetGap) - PresetGap);
            Self->PresetHit = MakeHitArea(Host, W, Pad, PresetTop, Width, PresetSize);
        }
        return Self;
    }

    void ColorPicker::Open(uint32_t* Value, const wchar_t* Caption_, const ChangeFn OnChange, void* Argument) {
        Target = Value;
        Changed = OnChange;
        ChangeArgument = Argument;
        Dragging = Drag::None;
        Seen = Target ? *Target : 0xFFFFFFFFu;
        ToHsv(Seen, Hue, Saturation, Brightness);
        if (Caption) Caption->SetText(Caption_ ? Caption_ : L"");
        LayOut();
        Show(Frame, true);
        Frame->BubbleUp();
    }

    void ColorPicker::Close() {
        Show(Frame, false);
        Dragging = Drag::None;
        Target = nullptr;
    }

    bool ColorPicker::IsOpen() const {
        return Frame && Frame->isVisible;
    }

    bool ColorPicker::IsEditing(const uint32_t* Value) const {
        return IsOpen() && Target == Value;
    }

    void ColorPicker::LayOut() {
        Tint(HueFill, ToColor(FromHsv(Hue, 1.0f, 1.0f)));
        Tint(Preview, ToColor(Seen));
        const auto RingX = static_cast<int16_t>(Pad + std::lround(Saturation * (FieldWidth - 1)) - 5);
        const auto RingY = static_cast<int16_t>(FieldTop + std::lround((1.0f - Brightness) * (FieldHeight - 1)) - 5);
        if (Ring) Place(Ring, RingX, RingY, 11, 11);
        const auto NotchX = static_cast<int16_t>(Pad + std::lround(Hue / 360.0f * (FieldWidth - 1)) - 2);
        if (Notch) Place(Notch, NotchX, HueTop - 3, 5, HueHeight + 6);
        if (Code) {
            wchar_t Text[16]{};
            swprintf(Text, std::size(Text), L"#%06X", Seen & 0xFFFFFFu);
            Code->SetText(Text);
        }
    }

    void ColorPicker::Apply(const uint32_t Argb) {
        Seen = Argb;
        LayOut();
        if (!Target || *Target == Argb) return;
        *Target = Argb;
        if (Changed) Changed(ChangeArgument, Argb);
    }

    void ColorPicker::Tick(const TickContext& Context) {
        const bool Down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        const bool Pressed = Down && !WasDown;
        WasDown = Down;
        if (!Frame || !ShownOnScreen(Frame)) {
            Dragging = Drag::None;
            return;
        }
        if (Target && *Target != Seen) {
            Seen = *Target;
            ToHsv(Seen, Hue, Saturation, Brightness);
            LayOut();
        }
        if (Pressed) {
            if (FieldHit && FieldHit->hovered) Dragging = Drag::Field;
            else if (HueHit && HueHit->hovered) Dragging = Drag::Hue;
            else if (PresetHit && PresetHit->hovered) {
                int32_t Left = 0, Top = 0;
                ScreenOrigin(PresetHit, Left, Top);
                const int Index = (Context.mouseX - Left) / (PresetSize + PresetGap);
                if (Index >= 0 && Index < static_cast<int>(Presets.size())) {
                    ToHsv(Presets[static_cast<size_t>(Index)], Hue, Saturation, Brightness);
                    Apply(Presets[static_cast<size_t>(Index)]);
                }
            }
        }
        if (!Down) Dragging = Drag::None;
        if (Dragging == Drag::Field) {
            int32_t Left = 0, Top = 0;
            ScreenOrigin(FieldHit, Left, Top);
            Saturation = std::clamp(static_cast<float>(Context.mouseX - Left) / static_cast<float>(FieldWidth - 1), 0.0f, 1.0f);
            Brightness = 1.0f - std::clamp(static_cast<float>(Context.mouseY - Top) / static_cast<float>(FieldHeight - 1), 0.0f, 1.0f);
            Apply(FromHsv(Hue, Saturation, Brightness));
        } else if (Dragging == Drag::Hue) {
            int32_t Left = 0, Top = 0;
            ScreenOrigin(HueHit, Left, Top);
            Hue = std::clamp(static_cast<float>(Context.mouseX - Left) / static_cast<float>(FieldWidth - 1), 0.0f, 1.0f) * 359.9f;
            Apply(FromHsv(Hue, Saturation, Brightness));
        }
    }

    ColorButton* ColorButton::Create(const ModHost* Host, TLBSWidget* Parent, const int16_t X, const int16_t Y, const int16_t Width,
                                     const int16_t Height, uint32_t* Value) {
        auto* Self = new ColorButton();
        Self->Value = Value;
        Self->Border = MakeFill(Host, Parent, X, Y, Width, Height, Color(255, 0, 0, 0));
        Self->Fill = MakeFill(Host, Parent, static_cast<int16_t>(X + 1), static_cast<int16_t>(Y + 1), static_cast<int16_t>(Width - 2),
                              static_cast<int16_t>(Height - 2), Color(255, 255, 255, 255));
        Self->Hit = MakeHitArea(Host, Parent, X, Y, Width, Height);
        if (!Self->Border || !Self->Fill || !Self->Hit) {
            delete Self;
            return nullptr;
        }
        Self->Shown = Value ? *Value : 0xFFFFFFFFu;
        Self->Fill->color = ToColor(Self->Shown);
        return Self;
    }

    bool ColorButton::Tick() {
        const bool Down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        const bool Pressed = Down && !WasDown;
        WasDown = Down;
        if (Value && *Value != Shown) {
            Shown = *Value;
            Tint(Fill, ToColor(Shown));
        }
        return Pressed && Hit && Hit->hovered && ShownOnScreen(Hit);
    }
}
