// Bluesglow – the window as the plugin formats see it (DPF)
//
// Only the connection: what the plugin says goes to the Session, mouse and keyboard to the Ui, and what
// these two want back to the host. The values and what one can do with them: Session.hpp. Pages, controls
// and pictures: plugin/ui.
#include "DistrhoUI.hpp"

#include "InsideLink.hpp"
#include "KeyboardFocus.hpp"
#include "Session.hpp"
#include "ui/Ui.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>

START_NAMESPACE_DISTRHO

class BluesglowUI : public UI, public bf::SessionHost, public bf::ui::UiHost {
public:
    BluesglowUI()
        : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT), session_(*this)
    {
        loadSharedResources();   // letters that the font of the window does not have
        setGeometryConstraints(static_cast<uint>(bf::ui::kWidth * 0.5f), static_cast<uint>(bf::ui::kHeight * 0.5f), true);
        const double size = session_.windowSize() > 0 ? 0.01 * session_.windowSize() : getScaleFactor();
        if (std::fabs(size - 1.0) > 0.01) resize(size);
        ui_ = std::make_unique<bf::ui::Ui>(getContext(), session_, *this);
        followWindow();
    }
    ~BluesglowUI() override { session_.closing(); }

protected:
    // ---------------------------------------------------------------- from the plugin
    void parameterChanged(uint32_t index, float value) override
    {
        const int p = static_cast<int>(index);
        const float scale = static_cast<float>(getWidth()) / bf::ui::kWidth;
        if (session_.hostValue(p, value, 38.0f * scale) && ui_->shows(p)) UI::repaint();
    }
    void programLoaded(uint32_t index) override { session_.hostProgram(static_cast<int>(index)); }
    void stateChanged(const char* key, const char* value) override { session_.hostText(key, value != nullptr ? value : ""); }

    void uiFileBrowserSelected(const char* filename) override
    {
        if (filename != nullptr && *filename != 0) session_.loadIr(filename);
    }

    void uiIdle() override
    {
        followWindow();
        session_.idle();
        ui_->idle();
        if (ui_->typing != bf::ui::Typing::None && now() < keyboardUntil_) getWindow().focus();
        if (ui_->wantsRepaint()) UI::repaint();
    }

    // ---------------------------------------------------------------- picture, mouse, keyboard
    void onNanoDisplay() override { ui_->draw(static_cast<float>(getWidth()) / bf::ui::kWidth); }

    bool onMouse(const MouseEvent& ev) override
    {
        if (ev.button != 1) return false;
        // the time of the click itself: a busy window hears of it later
        const std::uint32_t at = ev.time != 0 ? ev.time : static_cast<std::uint32_t>(static_cast<std::int64_t>(1000.0 * now()));
        ui_->mouse(ev.press, onCanvas(ev.pos.getX()), onCanvas(ev.pos.getY()), shift(ev.mod), at);
        return handled();
    }
    bool onMotion(const MotionEvent& ev) override
    {
        ui_->motion(onCanvas(ev.pos.getX()), onCanvas(ev.pos.getY()), shift(ev.mod));
        return handled();
    }
    bool onScroll(const ScrollEvent& ev) override
    {
        ui_->wheel(static_cast<float>(ev.delta.getY()), onCanvas(ev.pos.getX()), onCanvas(ev.pos.getY()), shift(ev.mod));
        return handled();
    }
    bool onKeyboard(const KeyboardEvent& ev) override
    {
        using Key = bf::ui::Ui::Key;
        if (ui_->typing == bf::ui::Typing::None) return false;   // the host gets its keys
        if (!ev.press) return true;
        Key k = Key::Other;
        if (ev.key == DGL_NAMESPACE::kKeyEnter) k = Key::Enter;
        else if (ev.key == DGL_NAMESPACE::kKeyEscape) k = Key::Escape;
        else if (ev.key == DGL_NAMESPACE::kKeyBackspace || ev.key == DGL_NAMESPACE::kKeyDelete) k = Key::Backspace;
        else if (ev.key == DGL_NAMESPACE::kKeyUp) k = Key::Up;
        else if (ev.key == DGL_NAMESPACE::kKeyDown) k = Key::Down;
        ui_->key(k);
        return handled();
    }
    bool onCharacterInput(const CharacterInputEvent& ev) override
    {
        if (!ui_->character(ev.character, ev.string)) return false;
        return handled();
    }

private:
    float onCanvas(double pixels) const { return static_cast<float>(pixels) * bf::ui::kWidth / static_cast<float>(getWidth()); }
    static bool shift(uint mod) { return (mod & DGL_NAMESPACE::kModifierShift) != 0; }
    bool handled()
    {
        if (ui_->wantsRepaint()) UI::repaint();
        return true;
    }
    // Windows says nothing about a window that opens in its final size, as it does on a screen at 150 %. The plugin
    // would go on with the size at 100 %, and every click would arrive somewhere else
    void followWindow()
    {
        const DGL_NAMESPACE::Size<uint> now = getWindow().getSize();
        if (now.getWidth() < 2 || now.getHeight() < 2 || now == getSize()) return;
        DGL_NAMESPACE::Widget::setSize(now);
        UI::repaint();
    }
    void resize(double size)
    {
        setSize(static_cast<uint>(std::lround(bf::ui::kWidth * size)), static_cast<uint>(std::lround(bf::ui::kHeight * size)));
    }

    // ---------------------------------------------------------------- what the session wants
    void held(int param, bool on) override { editParameter(static_cast<uint32_t>(param), on); }
    void send(int param, float value) override { setParameterValue(static_cast<uint32_t>(param), value); }
    void store(const char* key, const char* text) override { setState(key, text); }
    void repaint() noexcept override { UI::repaint(); }
    double now() const override
    {
        using namespace std::chrono;
        return duration<double>(steady_clock::now().time_since_epoch()).count();
    }
    double sampleRate() const override { return getSampleRate(); }

    // ---------------------------------------------------------------- what the window wants
    void askForIr(const std::string& folder) override
    {
        FileBrowserOptions opts;
        opts.title = "Bluesglow: load a cabinet impulse response (WAV)";
        if (!folder.empty()) opts.startDir = folder.c_str();
        openFileBrowser(opts);
    }
    // The window of a plugin does not get the keys by itself: the DAW has them, and in most formats nobody
    // hands them on. The window manager may give them to the DAW just after the click, so ask again for a moment
    void takeKeyboard() override
    {
        const std::uintptr_t own = getWindow().getNativeWindowHandle(), owner = bf::keyboardOwner(own);
        if (owner != own) keyboardBack_ = owner;   // another click into the field changes nothing
        getWindow().focus();
        keyboardUntil_ = now() + 0.4;
    }
    void giveKeyboardBack() override { bf::returnKeyboard(getWindow().getNativeWindowHandle(), keyboardBack_); }
    void resizeTo(int percent) override { resize(0.01 * percent); }
    int lookInside(int amp, int part, bf::ckt::AmpReading& r) override
    {
        const int number = static_cast<int>(std::lround(session_.value(bf::kMeterInside)));
        if (number != insideNumber_ || !inside_) {
            inside_ = bf::InsideLink::find(number);
            insideNumber_ = number;
        }
        if (!inside_) return -1;
        inside_->look(amp, part);
        return static_cast<int>(inside_->read(r) & 0x7fffffffu);
    }
    int size() const override { return static_cast<int>(std::lround(100.0 * getWidth() / static_cast<double>(bf::ui::kWidth))); }

    bf::Session session_;
    std::unique_ptr<bf::ui::Ui> ui_;
    std::shared_ptr<bf::ckt::AmpProbe> inside_;   // the running amp of the plugin, for the page "Inside the Amp"
    int insideNumber_ = 0;
    std::uintptr_t keyboardBack_ = 0;   // the window that had the keyboard before
    double keyboardUntil_ = 0.0;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BluesglowUI)
};

UI* createUI()
{
    return new BluesglowUI();
}

END_NAMESPACE_DISTRHO
