#pragma once
#include <cstdint>
#include "ModContract.h"
#include "TEWCustomPanelWidget.h"
#include "TEWCustomButtonWidget.h"
#include "TEWGraphicButtonWidget.h"
#include "TEWEditWidget.h"
#include "TEWButtonWidget.h"
#include "TEWControlWidget.h"
#include <string>
#include <vector>

namespace WidgetKit {
    using ClickFn = void(__cdecl*)(void* Argument);

    void SetOnClick(TEWCustomButtonWidget* Button, ClickFn Function, void* Argument);

    TEWGraphicButtonWidget* CreateCheckbox(const ModHost* Host, int16_t X, int16_t Y, bool* Value,
                                           ClickFn OnChange = nullptr, void* Argument = nullptr);
    void SetChecked(TEWGraphicButtonWidget* Checkbox, bool Checked);

    int MeasureText(uint8_t Font, const wchar_t* Text);

    struct EditBox {
        TEWCustomPanelWidget* Frame;
        TEWEditWidget* Edit;
    };
    EditBox CreateEditBox(const ModHost* Host, int16_t X, int16_t Y, uint16_t Width, uint16_t Height);

    class Dropdown {
    public:
        using PickFn = void(__cdecl*)(void* Argument, int Index);

        struct Desc {
            int16_t X = 0;
            int16_t Y = 0;
            int16_t Width = 140;
            int VisibleRows = 10;
            const wchar_t* Placeholder = L"";
            bool Filterable = true;
            PickFn OnPick = nullptr;
            void* Argument = nullptr;
        };

        static Dropdown* Create(const ModHost* Host, const Desc& Desc);

        TLBSWidget* Widget() const { return Root; }
        void SetItems(std::vector<std::wstring> NewItems);
        void SetSelected(int Index);
        int Selected() const { return SelectedIndex; }
        bool IsOpen() const { return Open; }
        void SetOpen(bool NowOpen);
        void Tick(const TickContext& Context);

    private:
        struct RowBinding {
            Dropdown* Owner;
            int Slot;
        };

        static void __cdecl OnToggle(void* Argument);
        static void __cdecl OnRow(void* Argument);
        static void __cdecl OnPrevPage(void* Argument);
        static void __cdecl OnNextPage(void* Argument);

        void Refilter();
        void LayOut();
        void ScrollBy(int Rows);
        bool IsCursorOverList(int32_t MouseX, int32_t MouseY) const;

        Desc Settings;
        TLBSWidget* Root = nullptr;
        TEWButtonWidget* Header = nullptr;
        TEWGraphicButtonWidget* Arrow = nullptr;
        EditBox Filter{};
        std::vector<TEWButtonWidget*> Rows;
        std::vector<RowBinding*> Bindings;
        TEWGraphicButtonWidget* PrevPage = nullptr;
        TEWGraphicButtonWidget* NextPage = nullptr;
        TEWLabel* PageLabel = nullptr;
        // dark strip behind the arrows and "1-8 / 20", so text under the open list doesn't show through
        TEWControlWidget* PageBack = nullptr;

        std::vector<std::wstring> Items;
        std::vector<int> Matches;
        std::wstring FilterText;
        int SelectedIndex = -1;
        int Scroll = 0;
        bool Open = false;
    };

    class Slider {
    public:
        using ChangeFn = void(__cdecl*)(void* Argument, int Value);

        struct Desc {
            int16_t X = 0;
            int16_t Y = 0;
            int16_t Width = 160;
            int Min = 0;
            int Max = 100;
            int Step = 1;
            int* Value = nullptr;
            int16_t ValueWidth = 40;
            const wchar_t* Suffix = nullptr;
            ChangeFn OnChange = nullptr;
            void* Argument = nullptr;
        };

        static Slider* Create(const ModHost* Host, const Desc& Desc);

        TLBSWidget* Widget() const { return Root; }
        int Value() const { return Shown; }
        void SetValue(int Value);
        void Tick(const TickContext& Context);

    private:
        void LayOut();
        void Change(int Value);
        int ValueAt(int32_t MouseX) const;

        Desc Settings;
        TLBSWidget* Root = nullptr;
        TEWCustomPanelWidget* Track = nullptr;
        TEWControlWidget* Knob = nullptr;
        TEWGraphicButtonWidget* Hit = nullptr;
        TEWLabel* ValueLabel = nullptr;
        int Shown = 0;
        bool Dragging = false;
        bool WasDown = false;
    };

    class ColorPicker {
    public:
        using ChangeFn = void(__cdecl*)(void* Argument, uint32_t Argb);

        struct Desc {
            int16_t X = 0;
            int16_t Y = 0;
            std::vector<uint32_t> Presets;
        };

        static ColorPicker* Create(const ModHost* Host, const Desc& Desc);

        TEWCustomPanelWidget* Window() const { return Frame; }
        void Open(uint32_t* Value, const wchar_t* Caption, ChangeFn OnChange, void* Argument);
        void Close();
        bool IsOpen() const;
        bool IsEditing(const uint32_t* Value) const;
        void Tick(const TickContext& Context);

    private:
        enum class Drag { None, Field, Hue };
        void LayOut();
        void Apply(uint32_t Argb);

        const ModHost* Host = nullptr;
        std::vector<uint32_t> Presets;
        TEWCustomPanelWidget* Frame = nullptr;
        TEWLabel* Caption = nullptr;
        TEWLabel* Code = nullptr;
        TEWControlWidget* HueFill = nullptr;
        TEWControlWidget* Ring = nullptr;
        TEWControlWidget* Notch = nullptr;
        TEWControlWidget* Preview = nullptr;
        TEWGraphicButtonWidget* FieldHit = nullptr;
        TEWGraphicButtonWidget* HueHit = nullptr;
        TEWGraphicButtonWidget* PresetHit = nullptr;
        uint32_t* Target = nullptr;
        ChangeFn Changed = nullptr;
        void* ChangeArgument = nullptr;
        uint32_t Seen = 0xFFFFFFFFu;
        float Hue = 0.0f;
        float Saturation = 0.0f;
        float Brightness = 1.0f;
        Drag Dragging = Drag::None;
        bool WasDown = false;
    };

    class ColorButton {
    public:
        static ColorButton* Create(const ModHost* Host, TLBSWidget* Parent, int16_t X, int16_t Y, int16_t Width, int16_t Height,
                                   uint32_t* Value);
        bool Tick();

    private:
        uint32_t* Value = nullptr;
        uint32_t Shown = 0;
        TEWControlWidget* Border = nullptr;
        TEWControlWidget* Fill = nullptr;
        TEWGraphicButtonWidget* Hit = nullptr;
        bool WasDown = false;
    };

    TLBSWidget* CreateLabeledCheckbox(const ModHost* Host, int16_t X, int16_t Y, const wchar_t* Text,
                                      int16_t TextWidth, bool* Value,
                                      ClickFn OnChange = nullptr, void* Argument = nullptr);

    enum class WindowStyle : uint8_t {
        Plain,
        Tabbed,
    };

    struct WindowDesc {
        WindowStyle Style;
        int16_t X;
        int16_t Y;
        uint16_t Width;
        uint16_t Height;
        const wchar_t* Title;
        bool HasCloseButton;
    };

    TEWCustomPanelWidget* CreateGameWindow(const ModHost* Host, const WindowDesc& Desc);
    void CloseOnEscape(const ModHost* Host, TEWCustomPanelWidget* Window);

    enum class GameTabEdge : uint8_t { Bottom, Top };
    constexpr int16_t GameTabsBottom = 73;
    struct GameTab {
        TEWGraphicButtonWidget* Button = nullptr;
        TEWLabel* Caption = nullptr;
    };
    GameTab CreateGameTab(const ModHost* Host, TEWCustomPanelWidget* Window, int Index, int Count, const wchar_t* Caption,
                          ClickFn OnClick, void* Argument, GameTabEdge Edge = GameTabEdge::Bottom);
    void PlaceGameTab(const TEWCustomPanelWidget* Window, const GameTab& Tab, int Index, int Count,
                      GameTabEdge Edge = GameTabEdge::Bottom);
    void SetGameTabOpen(const GameTab& Tab, bool Open);

    struct UiImage {
        int32_t Id = 0;
        uint16_t Width = 0;
        uint16_t Height = 0;
        explicit operator bool() const { return Id != 0; }
    };

    UiImage LoadUiImageResource(const ModHost* Host, HMODULE Module, const char* ResourceName);

    UiImage LoadUiImageFile(const ModHost* Host, const char* Path);

    TEWControlWidget* CreateImage(const ModHost* Host, const UiImage& Image, int16_t X, int16_t Y,
                                  AtlasFrame Frame = {0, 0, 0, 0});

    class WindowRaiser {
    public:
        void Tick(TLBSWidget* Window, const TickContext& Context);

    private:
        bool WasDown = false;
    };
}
