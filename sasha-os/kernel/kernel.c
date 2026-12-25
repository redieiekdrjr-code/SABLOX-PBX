#include <stdint.h>
#include <stddef.h>

#define MB2_BOOT_MAGIC 0x36D76289u
#define COLOR_BG       0x101827u
#define COLOR_PANEL    0x18263Au
#define COLOR_PANEL2   0x21344Cu
#define COLOR_ACCENT   0x39A7FFu
#define COLOR_WHITE    0xF2F6FCu
#define COLOR_MUTED    0xA9B8CCu
#define COLOR_GREEN    0x54D69A
#define COLOR_YELLOW   0xF4C96B
#define COLOR_RED      0xF07878

static volatile uint32_t *fb;
static uint32_t fb_width, fb_height, fb_pitch;
static uint32_t screen = 0; /* 0 desktop, 1 files, 2 settings, 3 start menu */

static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

static void pixel(uint32_t x, uint32_t y, uint32_t color) {
    if (!fb || x >= fb_width || y >= fb_height) return;
    volatile uint32_t *row = (volatile uint32_t *)((uintptr_t)fb + (uintptr_t)y * fb_pitch);
    row[x] = color;
}

static void rect(int x, int y, int w, int h, uint32_t color) {
    if (w <= 0 || h <= 0) return;
    for (int yy = 0; yy < h; ++yy)
        for (int xx = 0; xx < w; ++xx)
            if (x + xx >= 0 && y + yy >= 0)
                pixel((uint32_t)(x + xx), (uint32_t)(y + yy), color);
}

static const uint8_t font[36][7] = {
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
    {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14}
};

static void character(int x, int y, char c, uint32_t color, int scale) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    int index = -1;
    if (c >= 'A' && c <= 'Z') index = c - 'A';
    else if (c >= '0' && c <= '9') index = 26 + c - '0';
    if (index < 0) return;
    for (int row = 0; row < 7; ++row)
        for (int col = 0; col < 5; ++col)
            if (font[index][row] & (1u << (4 - col)))
                rect(x + col * scale, y + row * scale, scale, scale, color);
}

static void text(int x, int y, const char *s, uint32_t color, int scale) {
    while (*s) {
        if (*s == ' ') { x += 4 * scale; ++s; continue; }
        character(x, y, *s++, color, scale);
        x += 6 * scale;
    }
}

static void centered(int y, const char *s, uint32_t color, int scale) {
    int width = 0;
    for (const char *p = s; *p; ++p) width += (*p == ' ' ? 4 : 6) * scale;
    text(((int)fb_width - width) / 2, y, s, color, scale);
}

static void window_frame(const char *title) {
    int w = (int)fb_width - 180;
    int h = (int)fb_height - 190;
    int x = 90, y = 65;
    rect(x + 5, y + 7, w, h, 0x080D16u);
    rect(x, y, w, h, COLOR_PANEL);
    rect(x, y, w, 34, COLOR_PANEL2);
    text(x + 16, y + 12, title, COLOR_WHITE, 2);
    rect(x + w - 26, y + 10, 12, 12, COLOR_RED);
}

static void desktop(void) {
    rect(0, 0, (int)fb_width, (int)fb_height, COLOR_BG);
    for (uint32_t y = 0; y < fb_height - 54; ++y) {
        uint8_t shade = (uint8_t)(20 + (y * 22u / (fb_height ? fb_height : 1)));
        rect(0, (int)y, (int)fb_width, 1, rgb(10, shade, (uint8_t)(30 + shade)));
    }
    /* Abstract Sasha OS wallpaper mark. */
    int cx = (int)fb_width - 150, cy = 150;
    rect(cx - 3, cy - 70, 6, 140, COLOR_ACCENT);
    rect(cx - 45, cy - 3, 90, 6, COLOR_ACCENT);
    rect(cx - 30, cy - 30, 60, 6, COLOR_ACCENT);
    rect(cx - 30, cy + 24, 60, 6, COLOR_ACCENT);
    text(34, 30, "SASHA OS", COLOR_WHITE, 3);
    text(36, 62, "YOUR COMPUTER. YOUR SYSTEM.", COLOR_MUTED, 1);

    rect(24, 120, 76, 76, COLOR_PANEL2);
    rect(42, 137, 40, 31, COLOR_ACCENT);
    rect(47, 142, 30, 21, COLOR_PANEL);
    text(24, 205, "FILES", COLOR_WHITE, 2);

    rect(24, 245, 76, 76, COLOR_PANEL2);
    rect(43, 263, 38, 38, COLOR_YELLOW);
    rect(50, 270, 24, 24, COLOR_PANEL);
    text(24, 330, "SETTINGS", COLOR_WHITE, 1);

    int bar_y = (int)fb_height - 54;
    rect(0, bar_y, (int)fb_width, 54, 0x0B1220u);
    rect(0, bar_y, (int)fb_width, 2, COLOR_ACCENT);
    rect(18, bar_y + 9, 108, 36, COLOR_ACCENT);
    text(36, bar_y + 21, "START", COLOR_WHITE, 2);
    text(145, bar_y + 22, "SASHA OS 0.2", COLOR_MUTED, 1);
    text((int)fb_width - 130, bar_y + 22, "READY", COLOR_GREEN, 1);
}

static void files_window(void) {
    desktop();
    window_frame("FILE MANAGER");
    int x = 112, y = 125;
    rect(x, y, 145, (int)fb_height - 270, COLOR_PANEL2);
    text(x + 16, y + 20, "PLACES", COLOR_MUTED, 1);
    text(x + 16, y + 58, "HOME", COLOR_WHITE, 2);
    text(x + 16, y + 91, "SYSTEM", COLOR_WHITE, 2);
    text(x + 16, y + 124, "MEDIA", COLOR_WHITE, 2);
    int fx = 285;
    rect(fx, y + 10, 54, 46, 0xD8A94Fu);
    rect(fx + 9, y + 22, 36, 25, 0xF4C96B);
    text(fx - 4, y + 68, "DOCUMENTS", COLOR_WHITE, 1);
    rect(fx + 150, y + 10, 54, 46, 0xD8A94Fu);
    rect(fx + 159, y + 22, 36, 25, 0xF4C96B);
    text(fx + 154, y + 68, "DOWNLOADS", COLOR_WHITE, 1);
    rect(fx + 300, y + 10, 54, 46, 0xD8A94Fu);
    rect(fx + 309, y + 22, 36, 25, 0xF4C96B);
    text(fx + 306, y + 68, "PICTURES", COLOR_WHITE, 1);
    text(285, y + 130, "DEMO VIEW - FILE STORAGE IS NEXT", COLOR_MUTED, 1);
}

static void settings_window(void) {
    desktop();
    window_frame("SYSTEM SETTINGS");
    int x = 125, y = 130;
    text(x, y, "ABOUT THIS COMPUTER", COLOR_ACCENT, 2);
    text(x, y + 42, "NAME: SASHA OS", COLOR_WHITE, 2);
    text(x, y + 78, "VERSION: 0.2 GRAPHICAL PREVIEW", COLOR_WHITE, 1);
    text(x, y + 116, "KERNEL: INDEPENDENT C KERNEL", COLOR_WHITE, 1);
    text(x, y + 154, "PLATFORM: x86 32-BIT", COLOR_WHITE, 1);
    text(x, y + 205, "DISPLAY", COLOR_ACCENT, 2);
    text(x, y + 240, "FRAMEBUFFER DESKTOP ACTIVE", COLOR_WHITE, 1);
    text(x, y + 285, "KEYBOARD: PS/2 BASIC INPUT", COLOR_WHITE, 1);
    text(x, y + 335, "MORE SETTINGS WILL BE ADDED", COLOR_MUTED, 1);
}

static void start_menu(void) {
    desktop();
    int y = (int)fb_height - 54 - 270;
    rect(18, y, 300, 252, COLOR_PANEL);
    rect(18, y, 300, 3, COLOR_ACCENT);
    text(42, y + 24, "SASHA OS", COLOR_WHITE, 2);
    text(42, y + 66, "1  DESKTOP", COLOR_WHITE, 2);
    text(42, y + 108, "2  FILE MANAGER", COLOR_WHITE, 2);
    text(42, y + 150, "3  SETTINGS", COLOR_WHITE, 2);
    text(42, y + 205, "PRESS ESC TO CLOSE", COLOR_MUTED, 1);
}

static void draw_screen(void) {
    if (!fb) return;
    if (screen == 1) files_window();
    else if (screen == 2) settings_window();
    else if (screen == 3) start_menu();
    else desktop();
}

static void keyboard_poll(void) {
    if ((inb(0x64) & 1u) == 0) return;
    uint8_t key = inb(0x60);
    if (key & 0x80u) return;
    uint32_t next = screen;
    if (key == 0x02) next = 0;      /* 1 */
    else if (key == 0x03) next = 1; /* 2 */
    else if (key == 0x04) next = 2; /* 3 */
    else if (key == 0x32) next = 3; /* M */
    else if (key == 0x01) next = 0; /* ESC */
    if (next != screen) { screen = next; draw_screen(); }
}

static int init_framebuffer(uint32_t magic, uint32_t *info) {
    if (magic != MB2_BOOT_MAGIC || !info) return 0;
    uint8_t *p = (uint8_t *)info + 8;
    uint8_t *end = (uint8_t *)info + info[0];
    while (p + 8 <= end) {
        uint32_t type = *(uint32_t *)p;
        uint32_t size = *(uint32_t *)(p + 4);
        if (size < 8 || p + size > end) break;
        if (type == 8 && size >= 32) {
            uint64_t address = *(uint64_t *)(p + 8);
            fb_pitch = *(uint32_t *)(p + 16);
            fb_width = *(uint32_t *)(p + 20);
            fb_height = *(uint32_t *)(p + 24);
            uint8_t bpp = p[28];
            uint8_t fb_type = p[29];
            if (bpp == 32 && fb_type == 1 && fb_width >= 640 && fb_height >= 480) {
                fb = (volatile uint32_t *)(uintptr_t)address;
                return 1;
            }
        }
        if (type == 0) break;
        p += (size + 7u) & ~7u;
    }
    return 0;
}

void kernel_main(uint32_t magic, uint32_t *info) {
    if (!init_framebuffer(magic, info)) {
        volatile uint16_t *vga = (volatile uint16_t *)0xB8000;
        const char *msg = "SASHA OS 0.2: FRAMEBUFFER NOT AVAILABLE";
        for (uint32_t i = 0; msg[i] && i < 80; ++i)
            vga[i] = (uint16_t)(0x1F00u | (uint8_t)msg[i]);
        for (;;) __asm__ volatile ("hlt");
    }
    draw_screen();
    for (;;) {
        keyboard_poll();
        __asm__ volatile ("pause");
    }
}
