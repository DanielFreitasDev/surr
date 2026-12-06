#include "EisInjector.h"

#include "SurrDebug.h"

#include <QSocketNotifier>
#include <QTimer>

#include <libei.h>
#include <sys/mman.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>

namespace surr {

namespace {
// evdev codes from linux/input-event-codes.h; they are NOT X11 keysyms.
constexpr uint32_t KEY_LEFTCTRL = 29;
constexpr uint32_t KEY_LEFTSHIFT = 42;
constexpr uint32_t KEY_V = 47;

/// Spacing between the steps of the combination. Zero would be valid by the
/// protocol (the frames carry a timestamp), but real applications
/// (Electron, GTK, terminals) filter modifiers with a debounce.
constexpr int kStepMs = 12;
constexpr int kHandshakeTimeoutMs = 3000;
} // namespace

struct EisInjector::Private {
    ei *context = nullptr;
    ei_seat *seat = nullptr;
    ei_device *device = nullptr;
    QSocketNotifier *notifier = nullptr;
    QTimer *stepTimer = nullptr;
    QTimer *handshakeTimer = nullptr;

    bool ready = false;
    uint32_t keyV = KEY_V;

    // State of the combination in progress.
    bool chordActive = false;
    bool chordShift = false;
    int step = 0;
    uint32_t sequence = 0;
};

EisInjector::EisInjector(QObject *parent) : QObject(parent), d(new Private)
{
    d->stepTimer = new QTimer(this);
    d->stepTimer->setSingleShot(true);
    d->stepTimer->setInterval(kStepMs);
    connect(d->stepTimer, &QTimer::timeout, this, &EisInjector::onStep);

    d->handshakeTimer = new QTimer(this);
    d->handshakeTimer->setSingleShot(true);
    connect(d->handshakeTimer, &QTimer::timeout, this, [this] {
        if (!d->ready) {
            qCWarning(SURR_INJECT) << "the compositor did not release the virtual keyboard in time";
            Q_EMIT injected(false,
                            QStringLiteral("The compositor did not release the virtual keyboard."));
        }
    });
}

EisInjector::~EisInjector()
{
    detach();
    delete d;
}

bool EisInjector::isReady() const { return d->ready; }

bool EisInjector::attach(int eisFd)
{
    detach();

    d->context = ei_new_sender(this);
    if (!d->context) {
        ::close(eisFd);
        return false;
    }
    ei_configure_name(d->context, "surr");

    // libei takes ownership of the descriptor from here on.
    if (ei_setup_backend_fd(d->context, eisFd) != 0) {
        qCWarning(SURR_INJECT) << "ei_setup_backend_fd refused the descriptor";
        ei_unref(d->context);
        d->context = nullptr;
        return false;
    }

    d->notifier = new QSocketNotifier(ei_get_fd(d->context), QSocketNotifier::Read, this);
    connect(d->notifier, &QSocketNotifier::activated, this, &EisInjector::onReadable);

    // The handshake bytes may already be in the buffer: without this manual
    // call, the notifier may never fire and the connection hangs.
    drainEvents();
    d->handshakeTimer->start(kHandshakeTimeoutMs);
    return true;
}

void EisInjector::detach()
{
    d->stepTimer->stop();
    d->handshakeTimer->stop();
    d->chordActive = false;

    // The notifier has to stop before the context: the fd it watches is
    // closed by ei_unref(). And `detach()` can be called from inside the
    // notifier's own slot (on EI_EVENT_DISCONNECT), so it is disarmed and
    // destroyed later: destroying a QObject during the emission of its own
    // signal is a use-after-free.
    if (d->notifier) {
        d->notifier->setEnabled(false);
        disconnect(d->notifier, nullptr, this, nullptr);
        d->notifier->deleteLater();
        d->notifier = nullptr;
    }

    if (d->device) {
        ei_device_unref(d->device);
        d->device = nullptr;
    }
    if (d->seat) {
        ei_seat_unref(d->seat);
        d->seat = nullptr;
    }
    if (d->context) {
        ei_unref(d->context);
        d->context = nullptr;
    }
    if (d->ready) {
        d->ready = false;
        Q_EMIT readyChanged(false);
    }
}

void EisInjector::onReadable() { drainEvents(); }

void EisInjector::drainEvents()
{
    if (!d->context) {
        return;
    }

    ei_dispatch(d->context); // socket → internal queue

    // Drain the QUEUE, not the socket. QSocketNotifier reports on the
    // descriptor; libei's queue is another thing, and stopping reading when
    // the fd stops being readable leaves events stuck: the class of bug the
    // previous app took days to find with select() in python-xlib.
    while (ei_event *event = ei_get_event(d->context)) {
        switch (ei_event_get_type(event)) {
        case EI_EVENT_CONNECT:
            qCDebug(SURR_INJECT) << "EIS connected";
            break;

        case EI_EVENT_SEAT_ADDED: {
            ei_seat *seat = ei_event_get_seat(event);
            if (ei_seat_has_capability(seat, EI_DEVICE_CAP_KEYBOARD)) {
                d->seat = ei_seat_ref(seat);
                ei_seat_bind_capabilities(seat, EI_DEVICE_CAP_KEYBOARD, nullptr);
            }
            break;
        }

        case EI_EVENT_DEVICE_ADDED: {
            ei_device *dev = ei_event_get_device(event);
            if (ei_device_has_capability(dev, EI_DEVICE_CAP_KEYBOARD)) {
                d->device = ei_device_ref(dev);
                resolveKeycodes();
            }
            break;
        }

        case EI_EVENT_DEVICE_RESUMED:
            if (d->device && ei_event_get_device(event) == d->device) {
                d->handshakeTimer->stop();
                if (!d->ready) {
                    d->ready = true;
                    qCInfo(SURR_INJECT) << "virtual keyboard ready";
                    Q_EMIT readyChanged(true);
                }
            }
            break;

        case EI_EVENT_DEVICE_PAUSED:
            // Paused is not removed: the device comes back. Keeping it avoids
            // redoing the whole handshake on every focus change.
            if (d->device && ei_event_get_device(event) == d->device && d->ready) {
                d->ready = false;
                Q_EMIT readyChanged(false);
            }
            break;

        case EI_EVENT_DEVICE_REMOVED:
            if (d->device && ei_event_get_device(event) == d->device) {
                ei_device_unref(d->device);
                d->device = nullptr;
                if (d->ready) {
                    d->ready = false;
                    Q_EMIT readyChanged(false);
                }
            }
            break;

        case EI_EVENT_DISCONNECT:
            qCWarning(SURR_INJECT) << "EIS disconnected";
            ei_event_unref(event);
            detach();
            Q_EMIT disconnected();
            return;

        default:
            break;
        }
        ei_event_unref(event);
    }
}

void EisInjector::resolveKeycodes()
{
    d->keyV = KEY_V;
    if (!d->device) {
        return;
    }

    // Hard-coding 47 would break layouts like Dvorak: the paste key would end
    // up elsewhere, with no visible error. The compositor delivers the XKB
    // keymap, so the real code can be found.
    ei_keymap *keymap = ei_device_keyboard_get_keymap(d->device);
    if (!keymap || ei_keymap_get_type(keymap) != EI_KEYMAP_TYPE_XKB) {
        return;
    }

    const int fd = ei_keymap_get_fd(keymap);
    const size_t size = ei_keymap_get_size(keymap);
    if (fd < 0 || size == 0) {
        return;
    }

    void *mapped = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (mapped == MAP_FAILED) {
        return;
    }

    if (xkb_context *ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS)) {
        xkb_keymap *km = xkb_keymap_new_from_buffer(
            ctx, static_cast<const char *>(mapped), size - 1,
            XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);
        if (km) {
            const xkb_keycode_t min = xkb_keymap_min_keycode(km);
            const xkb_keycode_t max = xkb_keymap_max_keycode(km);
            for (xkb_keycode_t kc = min; kc <= max; ++kc) {
                const xkb_keysym_t *syms = nullptr;
                if (xkb_keymap_key_get_syms_by_level(km, kc, 0, 0, &syms) == 1
                    && syms[0] == XKB_KEY_v) {
                    d->keyV = kc - 8; // XKB keycode = evdev + 8
                    break;
                }
            }
            xkb_keymap_unref(km);
        }
        xkb_context_unref(ctx);
    }
    munmap(mapped, size);
    qCDebug(SURR_INJECT) << "evdev keycode of 'v' resolved:" << d->keyV;
}

void EisInjector::sendPaste() { beginChord(false); }
void EisInjector::sendTerminalPaste() { beginChord(true); }

void EisInjector::beginChord(bool withShift)
{
    if (d->chordActive) {
        return; // one combination at a time
    }
    if (!d->device || !d->ready) {
        Q_EMIT injected(false, QStringLiteral("The virtual keyboard is not available."));
        return;
    }

    d->chordActive = true;
    d->chordShift = withShift;
    d->step = 0;
    ei_device_start_emulating(d->device, ++d->sequence);
    onStep();
}

void EisInjector::onStep()
{
    if (!d->chordActive || !d->device) {
        return;
    }

    // Sequence: Ctrl↓ [Shift↓] V↓ V↑ [Shift↑] Ctrl↑
    // Each step is a frame of its own, spaced in time.
    const bool shift = d->chordShift;
    const int last = shift ? 5 : 3;

    auto key = [this](uint32_t code, bool press) {
        ei_device_keyboard_key(d->device, code, press);
        ei_device_frame(d->device, ei_now(d->context)); // frame = flush
    };

    if (!shift) {
        switch (d->step) {
        case 0: key(KEY_LEFTCTRL, true); break;
        case 1: key(d->keyV, true); break;
        case 2: key(d->keyV, false); break;
        case 3: key(KEY_LEFTCTRL, false); break;
        }
    } else {
        switch (d->step) {
        case 0: key(KEY_LEFTCTRL, true); break;
        case 1: key(KEY_LEFTSHIFT, true); break;
        case 2: key(d->keyV, true); break;
        case 3: key(d->keyV, false); break;
        case 4: key(KEY_LEFTSHIFT, false); break;
        case 5: key(KEY_LEFTCTRL, false); break;
        }
    }

    if (d->step >= last) {
        ei_device_stop_emulating(d->device);
        d->chordActive = false;
        Q_EMIT injected(true, QString());
        return;
    }

    ++d->step;
    // QTimer, never sleep: sleeping on the main thread would freeze D-Bus,
    // the level meter and the state machine.
    d->stepTimer->start();
}

} // namespace surr
