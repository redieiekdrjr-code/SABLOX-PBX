#include <stdint.h>
#include <stddef.h>

#define VGA ((volatile uint16_t*)0xB8000)
#define VGA_WIDTH 80
#define VGA_HEIGHT 25

static size_t row = 0;
static size_t col = 0;
static uint8_t color = 0x1F;

static void clear_screen(void) {
    for (size_t i = 0; i < VGA_WIDTH * VGA_HEIGHT; ++i)
        VGA[i] = ((uint16_t)color << 8) | ' ';
    row = 0;
    col = 0;
}

static void put_char(char c) {
    if (c == '\n') {
        col = 0;
        if (++row >= VGA_HEIGHT) row = 0;
        return;
    }
    VGA[row * VGA_WIDTH + col] = ((uint16_t)color << 8) | (uint8_t)c;
    if (++col >= VGA_WIDTH) {
        col = 0;
        if (++row >= VGA_HEIGHT) row = 0;
    }
}

static void print(const char *s) {
    while (*s) put_char(*s++);
}

/* Multiboot2 header: GRUB loads this kernel; the kernel itself is ours. */
__attribute__((used, section(".multiboot")))
static const uint32_t multiboot_header[] = {
    0xE85250D6, 0, 24, (uint32_t)(-(0xE85250D6u + 24u)),
    0, 0, 8
};

void kernel_main(uint32_t magic, uint32_t *info) {
    (void)info;
    clear_screen();
    print("SASHA OS 0.1\n");
    print("Independent experimental operating system\n");
    print("------------------------------------------\n\n");
    if (magic == 0x36D76289)
        print("Boot protocol: Multiboot2 OK\n");
    else
        print("Warning: unexpected bootloader signature\n");
    print("\nWelcome to Sasha OS!\n");
    print("Kernel started successfully.\n\n");
    print("This is an early text-mode prototype.\n");
    print("Next: keyboard input, memory manager,\n");
    print("drivers, filesystem and graphical desktop.\n");
    for (;;) __asm__ volatile ("hlt");
}
