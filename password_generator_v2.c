#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <gui/view_port.h>
#include <input/input.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>

#define PW_MIN 8
#define PW_MAX 32
#define PW_BUFFER 128
#define MAX_GENERATION_ATTEMPTS 128

typedef enum {
    ModeDigits = 0,
    ModeLetters,
    ModeAlphaNum,
    ModeSymbols,
    ModeGerman,
    ModeCount
} PasswordMode;

typedef enum {
    PageSettings = 0,
    PageOutput
} AppPage;

typedef struct {
    uint8_t length;
    PasswordMode mode;
    AppPage page;
    char password[PW_BUFFER];
    bool generated;
    bool running;
} AppState;

typedef struct {
    AppState state;
    FuriMessageQueue* queue;
    ViewPort* viewport;
} PasswordApp;

static const char* const digits[] = {
    "0","1","2","3","4","5","6","7","8","9"
};
static const char* const lower[] = {
    "a","b","c","d","e","f","g","h","i","j","k","l","m",
    "n","o","p","q","r","s","t","u","v","w","x","y","z"
};
static const char* const upper[] = {
    "A","B","C","D","E","F","G","H","I","J","K","L","M",
    "N","O","P","Q","R","S","T","U","V","W","X","Y","Z"
};
static const char* const symbols[] = {
    "!","\"","#","$","%","&","'","(",")","*","+",
    ",","-",".","/",":",";","<","=",">","?","@",
    "[","\\","]","^","_","{","|","}","~"
};
static const char* const german[] = {
    "ä","ö","ü","Ä","Ö","Ü","ß"
};

static uint32_t secure_below(uint32_t upper_bound) {
    // Use the Flipper hardware-backed HAL RNG. Rejection sampling avoids
    // modulo bias, so every value in [0, upper_bound) is equally likely.
    furi_check(upper_bound > 0);
    uint32_t threshold = (uint32_t)(-upper_bound) % upper_bound;
    uint32_t value;
    do {
        value = furi_hal_random_get();
    } while(value < threshold);
    return value % upper_bound;
}

typedef struct {
    const char** items;
    uint16_t count;
} CharSet;

static void append_set(CharSet* set, const char* const* items, uint16_t count) {
    for(uint16_t i = 0; i < count; i++) set->items[set->count++] = items[i];
}

/*
 * Small offline denylist of well-known weak passwords plus generic pattern
 * checks. This is intentionally not presented as a copy of RockYou:
 * the uploaded .rule file contains Hashcat transformation rules, not passwords.
 */
static const char* const denylist[] = {
    "password", "password1", "password123", "passwort", "passwort1",
    "123456", "12345678", "123456789", "1234567890", "0123456789",
    "qwerty", "qwertz", "asdfgh", "asdfghjkl", "zxcvbnm",
    "admin", "administrator", "letmein", "welcome", "iloveyou",
    "monkey", "dragon", "sunshine", "football", "master",
    "abc123", "111111", "000000", "1q2w3e4r", "qwerty123",
    "flipper", "flipperzero", "rockyou"
};

static bool contains_ci(const char* text, const char* needle) {
    size_t n = strlen(needle);
    if(n == 0) return true;
    for(const char* p = text; *p; p++) {
        size_t i = 0;
        while(i < n && p[i] &&
              tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) i++;
        if(i == n) return true;
    }
    return false;
}

static bool is_blacklisted(const char* password) {
    // Exact common-password entries.
    for(size_t i = 0; i < sizeof(denylist) / sizeof(denylist[0]); i++) {
        if(strcasecmp(password, denylist[i]) == 0) return true;
    }

    // Reject obvious repeated-character patterns (e.g. aaaaaaaa).
    size_t len = strlen(password);
    for(size_t i = 0; i + 3 < len; i++) {
        if(password[i] == password[i + 1] &&
           password[i] == password[i + 2] &&
           password[i] == password[i + 3]) return true;
    }

    // Reject four-or-more ascending/descending ASCII sequences.
    for(size_t i = 0; i + 3 < len; i++) {
        unsigned char a = (unsigned char)password[i];
        unsigned char b = (unsigned char)password[i + 1];
        unsigned char c = (unsigned char)password[i + 2];
        unsigned char d = (unsigned char)password[i + 3];
        if((b == a + 1 && c == b + 1 && d == c + 1) ||
           (a == b + 1 && b == c + 1 && c == d + 1)) return true;
    }

    // Avoid recognizable weak fragments even when surrounded by random text.
    static const char* const weak_fragments[] = {
        "password", "passwort", "qwerty", "qwertz", "admin",
        "letmein", "welcome", "iloveyou", "rockyou"
    };
    for(size_t i = 0; i < sizeof(weak_fragments) / sizeof(weak_fragments[0]); i++) {
        if(contains_ci(password, weak_fragments[i])) return true;
    }
    return false;
}


static void generate_password(AppState* state) {
    const char* pool[100];
    CharSet set = {.items = pool, .count = 0};

    if(state->mode != ModeLetters) append_set(&set, digits, 10);
    if(state->mode != ModeDigits) {
        append_set(&set, lower, 26);
        append_set(&set, upper, 26);
    }
    if(state->mode == ModeSymbols || state->mode == ModeGerman)
        append_set(&set, symbols, 31);
    if(state->mode == ModeGerman) append_set(&set, german, 7);

    for(uint8_t attempt = 0; attempt < MAX_GENERATION_ATTEMPTS; attempt++) {
        const char* chosen[PW_MAX];
        uint8_t used = 0;

        // Ensure every class selected by the mode appears at least once.
        if(state->mode == ModeDigits) {
            chosen[used++] = digits[secure_below(10)];
        } else {
            chosen[used++] = lower[secure_below(26)];
            chosen[used++] = upper[secure_below(26)];
            if(state->mode == ModeAlphaNum || state->mode == ModeSymbols ||
               state->mode == ModeGerman)
                chosen[used++] = digits[secure_below(10)];
            if(state->mode == ModeSymbols || state->mode == ModeGerman)
                chosen[used++] = symbols[secure_below(31)];
            if(state->mode == ModeGerman)
                chosen[used++] = german[secure_below(7)];
        }

        while(used < state->length)
            chosen[used++] = set.items[secure_below(set.count)];

        // Cryptographically random Fisher-Yates shuffle.
        for(uint8_t i = state->length - 1; i > 0; i--) {
            uint8_t j = (uint8_t)secure_below((uint32_t)i + 1);
            const char* tmp = chosen[i];
            chosen[i] = chosen[j];
            chosen[j] = tmp;
        }

        state->password[0] = '\0';
        for(uint8_t i = 0; i < state->length; i++)
            strlcat(state->password, chosen[i], sizeof(state->password));

        if(!is_blacklisted(state->password)) {
            state->generated = true;
            return;
        }
    }

    // A highly unlikely fallback: do not show a password if all attempts fail.
    state->password[0] = '\0';
    state->generated = false;
}

static void draw_header_logo(Canvas* canvas) {
    // Compact 12x12 lock mark, reversed out in the dark title strip.
    canvas_draw_frame(canvas, 4, 5, 12, 9);
    canvas_draw_line(canvas, 7, 5, 7, 3);
    canvas_draw_line(canvas, 7, 3, 9, 1);
    canvas_draw_line(canvas, 9, 1, 12, 1);
    canvas_draw_line(canvas, 12, 1, 14, 3);
    canvas_draw_line(canvas, 14, 3, 14, 5);
    canvas_draw_dot(canvas, 10, 8);
    canvas_draw_line(canvas, 10, 9, 10, 12);
}

static uint8_t utf8_next(const char* text, size_t pos) {
    unsigned char c = (unsigned char)text[pos];
    if(c < 0x80) return 1;
    if((c & 0xE0) == 0xC0) return 2;
    if((c & 0xF0) == 0xE0) return 3;
    if((c & 0xF8) == 0xF0) return 4;
    return 1;
}

static void draw_password_centered(Canvas* canvas, const char* password) {
    // Two centered lines; split on UTF-8 character boundaries.
    char line1[PW_BUFFER] = {0};
    char line2[PW_BUFFER] = {0};
    size_t pos = 0;
    uint8_t count = 0;
    while(password[pos] && count < 16) {
        uint8_t n = utf8_next(password, pos);
        if(!password[pos + n - 1]) break;
        pos += n;
        count++;
    }
    memcpy(line1, password, pos);
    strlcpy(line2, password + pos, sizeof(line2));

    canvas_set_font(canvas, FontKeyboard);
    uint16_t w1 = canvas_string_width(canvas, line1);
    uint16_t w2 = canvas_string_width(canvas, line2);
    // Keep both rows within the clear content area.
    if(line2[0]) {
        canvas_draw_str(canvas, (128 - w1) / 2, 33, line1);
        canvas_draw_str(canvas, (128 - w2) / 2, 45, line2);
    } else {
        canvas_draw_str(canvas, (128 - w1) / 2, 38, line1);
    }
}


static const char* mode_short_label(PasswordMode mode) {
    switch(mode) {
    case ModeDigits: return "ZAHLEN";
    case ModeLetters: return "BUCHST.";
    case ModeAlphaNum: return "ZAHL+TXT";
    case ModeSymbols: return "TEXT+SZ";
    case ModeGerman: return "UML.+SZ";
    default: return "?";
    }
}

static void draw_callback(Canvas* canvas, void* context) {
    PasswordApp* app = context;
    AppState* s = &app->state;
    canvas_clear(canvas);
    canvas_set_color(canvas, ColorBlack);

    // Clean orange screen: dark text only, no filled title bar or separators.
    draw_header_logo(canvas);
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str(canvas, 23, 13, "PW GENERATOR");

    if(s->page == PageSettings) {
        // Simple two-row setup, with generous vertical spacing.
        canvas_set_font(canvas, FontSecondary);
        canvas_draw_str(canvas, 8, 31, "PW-LAENGE");

        canvas_set_font(canvas, FontPrimary);
        char len[8];
        snprintf(len, sizeof(len), "%u", s->length);
        canvas_draw_str(canvas, 103, 31, len);

        canvas_set_font(canvas, FontSecondary);
        canvas_draw_str(canvas, 8, 50, "PW-TYP");

        canvas_set_font(canvas, FontPrimary);
        canvas_draw_str(canvas, 68, 50, mode_short_label(s->mode));

        // Footer stays plain and unobstructed.
        canvas_set_font(canvas, FontSecondary);
        canvas_draw_str(canvas, 5, 63, "UP/DN LEN  L/R TYP  OK");
    } else {
        // Output page: only the password, without length/type metadata.
        if(s->generated && s->password[0]) {
            draw_password_centered(canvas, s->password);
        } else {
            canvas_set_font(canvas, FontPrimary);
            canvas_draw_str(canvas, 17, 40, "KEIN PASSWORT");
        }

        canvas_set_font(canvas, FontSecondary);
        canvas_draw_str(canvas, 8, 63, "OK: RENEW");
        canvas_draw_str(canvas, 78, 63, "LEFT: SETUP");
    }
}

static void input_callback(InputEvent* event, void* context) {
    PasswordApp* app = context;
    furi_message_queue_put(app->queue, event, FuriWaitForever);
}

static void handle_input(PasswordApp* app, InputEvent* event) {
    AppState* s = &app->state;
    if(event->type != InputTypePress && event->type != InputTypeRepeat) return;

    if(s->page == PageOutput) {
        switch(event->key) {
        case InputKeyBack:
            s->running = false;
            break;
        case InputKeyLeft:
            s->page = PageSettings;
            break;
        case InputKeyOk:
            generate_password(s);
            break;
        default:
            break;
        }
    } else {
        switch(event->key) {
        case InputKeyBack:
            s->running = false;
            break;
        case InputKeyUp:
            if(s->length < PW_MAX) s->length++;
            s->generated = false;
            break;
        case InputKeyDown:
            if(s->length > PW_MIN) s->length--;
            s->generated = false;
            break;
        case InputKeyLeft:
            s->mode = (s->mode == 0) ? ModeCount - 1 : s->mode - 1;
            s->generated = false;
            break;
        case InputKeyRight:
            s->mode = (s->mode + 1) % ModeCount;
            s->generated = false;
            break;
        case InputKeyOk:
            generate_password(s);
            s->page = PageOutput;
            break;
        default:
            break;
        }
    }
    view_port_update(app->viewport);
}

int32_t password_generator_app(void* p) {
    UNUSED(p);
    PasswordApp* app = malloc(sizeof(PasswordApp));
    furi_check(app);
    memset(app, 0, sizeof(PasswordApp));
    app->state.length = 20;
    app->state.mode = ModeGerman;
    app->state.page = PageSettings;
    app->state.running = true;
    app->queue = furi_message_queue_alloc(8, sizeof(InputEvent));
    app->viewport = view_port_alloc();
    view_port_draw_callback_set(app->viewport, draw_callback, app);
    view_port_input_callback_set(app->viewport, input_callback, app);

    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(gui, app->viewport, GuiLayerFullscreen);
    view_port_update(app->viewport);

    InputEvent event;
    while(app->state.running) {
        if(furi_message_queue_get(app->queue, &event, FuriWaitForever) == FuriStatusOk)
            handle_input(app, &event);
    }

    gui_remove_view_port(gui, app->viewport);
    furi_record_close(RECORD_GUI);
    view_port_free(app->viewport);
    furi_message_queue_free(app->queue);
    memset(app, 0, sizeof(PasswordApp));
    free(app);
    return 0;
}
