/*
RISARUN-2
NOTE: THIS IS THE DISPLAY VERSION THAT CONTAINS TIGR FOR A DISPLAY!

@ Regiel Glenn Salac / Lunarevex

This is a vCPU/Runner that reads .r file/s, calls RASM, and executes the instructions in a display via TIGR.
Though it also outputs into a terminal if ran through one.
*/

#define _POSIX_C_SOURCE 200809L // just in case someone compiles using -std=c11

#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "isa.h"
#include "rasm.h"

#include "tigr.h"

// temporary LLM stuff to cover every possible SOKOL dependency
#if defined(__linux__) && !defined(SAUDIO_USE_ALSA)
    #if !__has_include(<pulse/simple.h>)
        #if __has_include(<alsa/asoundlib.h>)
            #define SAUDIO_USE_ALSA
        #else
            #define SOKOL_DUMMY_BACKEND
        #endif
    #endif
#endif

#define SOKOL_IMPL
#include "sokol_audio.h"

#define MG_IMPLEMENTATION
#include "minigamepad.h"

// RAM + Registers
uint16_t mem[MEMSIZE];
uint16_t regs[4];
uint16_t PC = BOOTROM, SP = BOOTROM;

// VRAM + Screen
uint8_t vram[4096] = {0};
Tigr *screen = NULL;
uint16_t pixel_pos = 0;
bool screen_used = false;  
int tty_color = 1;              // terminal text color (default is GREEN / 1)

// Banks
#define MAXBANKS 16
#define BANKSIZE 2816 // 0x400-0xEFF private stack incl., change value if allocating a larger size to banks
uint16_t banks[MAXBANKS][BANKSIZE];
int num_banks = 0;
int cur_banks = 0; 

// Time-related + Halt
#define CYCLES_PER_TICK 10000       // 10,000 cycles * 10ms = 1MHz
struct timespec elapsed_time;
long end_time = 0;
int cycles = 0;
long last_tick = 0;

bool halted = false;

// Hardware Interrupts
long interrupt_next_tick = 0;
bool am_i_dnd = true;

// Audio
#define AUDIO_FREQ      441
#define AUDIO_VOLUME    0.2f            // 20%
uint16_t audio_index = 0;
int audio_timer = 0;
float audio_out = 0.2f;


// pitch (2 half cycle audio_index) = 44100 (AUDIO_FREQ) / (2 * audio_index)
void audio_tick(void) {
    float samples[AUDIO_FREQ];         // math: 44100Hz / 100 ticks = 441 samples
    
    for (int i = 0; i < AUDIO_FREQ; i++) {
        if (audio_index == 0) {
            samples[i] = 0.0f;         // silence
        }
        else {
            if (--audio_timer <= 0) { audio_timer = audio_index; audio_out = -audio_out; }
            samples[i] = audio_out;
        }
    }
    saudio_push(samples, AUDIO_FREQ);
}

// Controller - read_pad()
mg_gamepads gamepads = {0};

uint16_t read_pad(void) {
    uint16_t pad = 0;

    // KEYBOARD (BECAUSE I DON'T HAVE A CONTROLLER)
    if (tigrKeyHeld(screen, TK_UP)    || tigrKeyHeld(screen, 'W')) pad |= 0x001; // Up
    if (tigrKeyHeld(screen, TK_DOWN)  || tigrKeyHeld(screen, 'S')) pad |= 0x002; // Down
    if (tigrKeyHeld(screen, TK_LEFT)  || tigrKeyHeld(screen, 'A')) pad |= 0x004; // Left
    if (tigrKeyHeld(screen, TK_RIGHT) || tigrKeyHeld(screen, 'D')) pad |= 0x008; // Right
    if (tigrKeyHeld(screen, 'Z')      || tigrKeyHeld(screen, 'J')) pad |= 0x010; // A
    if (tigrKeyHeld(screen, 'X')      || tigrKeyHeld(screen, 'K')) pad |= 0x020; // B
    if (tigrKeyHeld(screen, 'C')      || tigrKeyHeld(screen, 'U')) pad |= 0x040; // X
    if (tigrKeyHeld(screen, 'V')      || tigrKeyHeld(screen, 'I')) pad |= 0x080; // Y
    if (tigrKeyHeld(screen, 'Q'))                                  pad |= 0x100; // L
    if (tigrKeyHeld(screen, 'E'))                                  pad |= 0x200; // R
    if (tigrKeyHeld(screen, TK_RETURN))                            pad |= 0x400; // Start
    if (tigrKeyHeld(screen, TK_TAB)   || tigrKeyHeld(screen, TK_SHIFT)) pad |= 0x800; // Select

    // CONTROLLER
    mg_gamepad *gp = gamepads.list.head;
    if (gp) {
        if (mg_gamepad_button_is_pressed(gp, MG_BUTTON_DPAD_UP))        pad |= 0x001;
        if (mg_gamepad_button_is_pressed(gp, MG_BUTTON_DPAD_DOWN))      pad |= 0x002;
        if (mg_gamepad_button_is_pressed(gp, MG_BUTTON_DPAD_LEFT))      pad |= 0x004;
        if (mg_gamepad_button_is_pressed(gp, MG_BUTTON_DPAD_RIGHT))     pad |= 0x008;
        if (mg_gamepad_button_is_pressed(gp, MG_BUTTON_SOUTH))          pad |= 0x010;
        if (mg_gamepad_button_is_pressed(gp, MG_BUTTON_EAST))           pad |= 0x020;
        if (mg_gamepad_button_is_pressed(gp, MG_BUTTON_WEST))           pad |= 0x040;
        if (mg_gamepad_button_is_pressed(gp, MG_BUTTON_NORTH))          pad |= 0x080;
        if (mg_gamepad_button_is_pressed(gp, MG_BUTTON_LEFT_SHOULDER))  pad |= 0x100;
        if (mg_gamepad_button_is_pressed(gp, MG_BUTTON_RIGHT_SHOULDER)) pad |= 0x200;
        if (mg_gamepad_button_is_pressed(gp, MG_BUTTON_START))          pad |= 0x400;
        if (mg_gamepad_button_is_pressed(gp, MG_BUTTON_BACK))           pad |= 0x800;
    }
    return pad & WORDMASK;
}

// Storage
#define SECTORS 16
#define OFFSETS 4096
uint16_t storage[SECTORS][OFFSETS];
uint16_t storage_sector = 0;
uint16_t storage_offset = 0;
bool naughty_storage = false;           // auto-save feature

void storage_load(void) {
    FILE *file = fopen("disk.bin", "rb");
    if (file) {
        fread(storage, sizeof(uint16_t), SECTORS * OFFSETS, file);
        fclose(file);
    }
}

void storage_save(void) {
    FILE *file = fopen("disk.bin", "wb");
    if (file) {
        fwrite(storage, sizeof(uint16_t), SECTORS * OFFSETS, file);
        fclose(file);
    }
}

// Kernel flag
bool bios_kernel_access = true;

// Follows 3-bit RBG (4 - R, 2 - B, 1 - G)
TPixel palette[8] = {
    {0,   0,   0,   255}, // 0 (000): Black
    {0,   255, 0,   255}, // 1 (001): Green
    {0,   0,   255, 255}, // 2 (010): Blue
    {0,   255, 255, 255}, // 3 (011): Cyan
    {255, 0,   0,   255}, // 4 (100): Red
    {255, 255, 0,   255}, // 5 (101): Yellow
    {255, 0,   255, 255}, // 6 (110): Magenta
    {255, 255, 255, 255}  // 7 (111): White
};

// TTY display
int display_key = 0;
char tty_buf[2048] = "";
int tty_len = 0;
int tty_col = 0;

void tty_add(char c) {
    putchar(c); fflush(stdout);     // debugging (shows terminal output stuff)
    if (c == 12) {                  // \f - clear everything
        tty_len = 0;
        tty_col = 0;
        tty_buf[0] = '\0';
        return;
    }

    if (c == '\b' || c == 127) {
        if (tty_len > 0) {
            if (tty_buf[--tty_len] != '\n' && tty_col > 0) { tty_col--; } 
            tty_buf[tty_len] = '\0';
        }
        return;
    }
    if (c < 32 && c != '\n') return;

    // Auto-wrap at 38 characters so text never cuts off the right edge!
    if (c != '\n' && tty_col >= 38) {
        tty_buf[tty_len++] = '\n';
        tty_col = 0;
    }

    if (tty_len >= 1900) { tty_len = 0; tty_col = 0; }      // remove safeguard if causing problems
    tty_buf[tty_len++] = c;
    tty_buf[tty_len] = '\0';
    tty_col = (c == '\n') ? 0 : tty_col + 1;

    // Keep at most 18 lines on screen so the bottom never clips below 256px
    int lines = 0;
    for (int i = 0; i < tty_len; i++) {
        if (tty_buf[i] == '\n') lines++;
    }
    while (lines > 12 || tty_len > 500) {
        int drop = 0;
        while (drop < tty_len && tty_buf[drop] != '\n') drop++;     // keep walking until \n
        if (drop == tty_len) break;                                 
        drop++;                                                     // end of the line, so include \n too

        for (int i = 0; i <= tty_len - drop; i++) {
            tty_buf[i] = tty_buf[i + drop];
        }
        tty_len -= drop;
        lines--;
    }
}


void render_screen(void) {
    mg_gamepads_poll(&gamepads);
    tigrClear(screen, palette[0]);
    for (int i = 0; i < 4096; i++) {
        if (vram[i]) { tigrFillRect(screen, (i & 63) * 4, (i >> 6) * 4, 4, 4, palette[vram[i]]); }// tigrPlot(screen, i & 63, i >> 6, palette[vram[i]]);
    }
    tigrPrint(screen, tfont, 8, 8, palette[tty_color], tty_buf);
    tigrUpdate(screen);
}

void push(uint16_t value) {
    SP = (SP - 1) & WORDMASK;
    if (SP < PROGRAM || SP >= BOOTROM) {
        fprintf(stderr, "Stack overflow. Please be careful.\n");
        halted = true;
        return;
    }
    mem[SP] = value;
}

uint16_t pop(void) {
    if (SP >= BOOTROM) {
        fprintf(stderr, "Stack underflow. Please be careful.\n");
        halted = true;
        return 0;
    }

    uint16_t value = mem[SP];
    SP = (SP + 1) & WORDMASK;
    return value;
}

long time_currenttick(void) {
    clock_gettime(CLOCK_MONOTONIC, &elapsed_time);
    return (elapsed_time.tv_sec * 100) + (elapsed_time.tv_nsec / 10000000);
}


int main(int argc, char *argv[]){
    // WINDOW SHENANIGANS
    screen = tigrWindow(256, 256, "R Operating System", TIGR_3X | TIGR_RETINA);
    mg_gamepads_init(&gamepads);
    saudio_setup(&(saudio_desc){0});

   if (argc < 3 || argc > MAXBANKS + 3) {
        printf("Usage: ./risarun ROS/bios.r ROS/kernel.r [bank0.r] [bank1.r]...\n");
        return 1;
    }

    if (assemble(argv[1], BOOTROM, &mem[BOOTROM], 240) < 0) { return 1; }
    if (assemble(argv[2], KERNEL,  &mem[KERNEL], 1024) < 0) { return 1; }

    num_banks = argc - 3;

    for (int i = 0; i < num_banks; i++) {
        // 2560 is BANKSIZE but without the private stack, safeguard to prevent spilling
        if (assemble(argv[i + 3], PROGRAM, banks[i], 2560) < 0) { return 1; }
    }

    if (num_banks > 0) { memcpy(&mem[PROGRAM], banks[0], BANKSIZE * sizeof(uint16_t)); }

    last_tick = time_currenttick();

    storage_load();

    while (!halted) {
        if (!am_i_dnd && time_currenttick() >= interrupt_next_tick) {
            interrupt_next_tick = time_currenttick() + 5;
            am_i_dnd = true;
            push(PC);
            PC = 0x010;
        }

        uint16_t current_PC = PC;
        bios_kernel_access = (current_PC < PROGRAM) || (current_PC >= BOOTROM);

        uint16_t instruction = mem[PC];
        PC = (PC + 0x001) & WORDMASK;

        int op = instruction >> 8;
        int rd = (instruction >> 6) & 3;
        int rs = (instruction >> 4) & 3;
        int so = instruction & 0xF;
        int im = instruction & 0x3F;
        int of = ((instruction & 0xFF) ^ 0x80) - 0x80;

        int signed_im = (im ^ 0x20) - 0x20;
        int signed_br = (regs[rd] ^ 0x800) - 0x800;

        switch (op) {
        // CORE/SYSTEM + STORE, JUMP, and CALL
        case OPCORE:
            if (so == HALT) { halted = true; }
            if (so == RETURN) { PC = pop() & WORDMASK; }
            if (so == PUSH) { push(regs[rs]);}
            if (so == DNDI) { am_i_dnd = true;}
            if (so == ENDI) { am_i_dnd = false; interrupt_next_tick = time_currenttick() + 5;}
            break;
        case STORE:
            uint16_t address = regs[rs];
            uint16_t value = regs[rd];
            if (address == MMIO_TTY) { tty_add(value & 0x7F); }
            else if (address == MMIO_KEY) { tty_color = value & 0x7F; }
            else if (address == PIXEL_POS) { pixel_pos = value & 0xFFF; }
            // y is the upper 6 bits to make it consistent with the whole (y*64 + x) thing
            else if (address == PIXEL_COL) { vram[pixel_pos] = value & 7; screen_used = true; }
            else if (address == PIXEL_FAS) { vram[pixel_pos] = value & 7; pixel_pos = (pixel_pos + 1) & 0xFFF; screen_used = true; }
            else if (address == SCREEN_CLR) { memset(vram, value & 7, 4096); screen_used = true; }
            else if (address == MMIO_TIME) { end_time = time_currenttick() + value; fflush(stdout); }
            else if (address == BANK_SEL) { 
                int next_bank = value & 0x00F;
                if (next_bank < MAXBANKS && next_bank != cur_banks) {
                    memcpy(banks[cur_banks], &mem[PROGRAM], BANKSIZE * sizeof(uint16_t));
                    memcpy(&mem[PROGRAM], banks[next_bank], BANKSIZE * sizeof(uint16_t));
                    cur_banks = next_bank;
                }
            }
            else if (address == STORAGE_SEC) { storage_sector = value & 0x00F; }
            else if (address == STORAGE_OFF) { storage_offset = value & 0xFFF; }
            else if (address == STORAGE_DAT) {
                storage[storage_sector][storage_offset] = value & WORDMASK;
                storage_offset = (storage_offset + 1) & 0xFFF;      // immediately move offset for speed
                naughty_storage = true;                             // gotta save!
            }
            else if (address == MMIO_AUDIO) { audio_index = value & WORDMASK; }
            else if (address < PROGRAM) {
                if (!bios_kernel_access) {
                    fprintf(stderr, "Kernel is write-protected, check your STORE commands.\n");
                    halted = true;
                }
                else { mem[address] = regs[rd]; }
            }
            else if (address < BOOTROM) { mem[address] = regs[rd]; }
            break;
        case JUMP:
            PC = (PC + of) & WORDMASK;
            break;
        case CALL:
            push(PC);
            PC = (PC + of) & WORDMASK;
            break;

        // COMPARATORS
        case BEQ:
            if (regs[rd] == 0) { PC = (PC + signed_im) & WORDMASK; }
            break;
        case BNE:
            if (regs[rd] != 0) { PC = (PC + signed_im) & WORDMASK; }
            break;
        case BLT:
            if (signed_br < 0) { PC = (PC + signed_im) & WORDMASK; }
            break;
        case BGT:
            if (signed_br > 0) { PC = (PC + signed_im) & WORDMASK; }
            break;
        
        // ALU
        case OPALU:
            if (so == ADDN) { regs[rd] = (regs[rd] + regs[rs]); }
            if (so == SUBN) { regs[rd] = (regs[rd] - regs[rs]); }
            if (so == ANDN) { regs[rd] = (regs[rd] & regs[rs]); }
            if (so == ORON) { regs[rd] = (regs[rd] | regs[rs]); }
            if (so == XORN) { regs[rd] = (regs[rd] ^ regs[rs]); }
            if (so == SHIL) { regs[rd] = regs[rs] << 1; }
            if (so == SHIR) { regs[rd] = regs[rs] >> 1; }
            if (so == POPO) { regs[rd] = pop(); }
            break;
        
        // IMMEDIATES
        case ADDC:
            regs[rd] = (regs[rd] + signed_im);
            break;
        case ANDC:
            regs[rd] = (regs[rd] & im);
            break;
        case OROC:
            regs[rd] = (regs[rd] | im);
            break;
        
        // LOHI AND LOAD
        case LOHI:
            regs[rd] = (im << 6);
            break;
        case LOAD:
            uint16_t load_address = regs[rs];
            if (load_address == MMIO_KEY) {
                if (!display_key) {
                    display_key = tigrReadChar(screen);
                    if (display_key == '\r') display_key = '\n';
                    if (display_key == 127) display_key = '\b';
                }
                regs[rd] = display_key ? 3 : 2;
            }
            else if (load_address == MMIO_TTY) {
                while (!display_key && !tigrClosed(screen)) {
                    render_screen();
                    display_key = tigrReadChar(screen);
                    if (display_key == '\r') display_key = '\n';
                    if (display_key == 127) display_key = '\b';
                }
                if (tigrClosed(screen)) halted = true;
                regs[rd] = display_key & 0x7F;
                display_key = 0;
            }
            else if (load_address == MMIO_RAND) { regs[rd] = rand() & WORDMASK; }
            else if (load_address == MMIO_TIME) { 
                long remaining_time = end_time - time_currenttick();
                regs[rd] = (remaining_time > 0) ? remaining_time : 0;
            }
            else if (load_address == BANK_SEL) { regs[rd] = cur_banks; }
            else if (load_address == MMIO_GAMEPAD) { regs[rd] = read_pad(); }
            else if (load_address == STORAGE_SEC) { regs[rd] = storage_sector; }
            else if (load_address == STORAGE_OFF) { regs[rd] = storage_offset; }
            else if (load_address == STORAGE_DAT) {
                regs[rd] = storage[storage_sector][storage_offset];
                storage_offset = (storage_offset + 1) & 0xFFF;      // immediately move offset for speed
            }
            else if (load_address == MMIO_AUDIO) { regs[rd] = audio_index; }
            else { regs[rd] = mem[load_address]; }
            break;

        default:
            printf("Unknown instruction %03X\n", instruction);
            halted = true;
            break;
        }
        regs[rd] &= WORDMASK;

        if (++cycles >= CYCLES_PER_TICK) {
            cycles = 0;

            audio_tick();

            if (naughty_storage) {
                storage_save();
                naughty_storage = false;
            }

            while (time_currenttick() == last_tick) {
                struct timespec request_rest = { 0, 100000L };
                nanosleep(&request_rest, NULL);
            }
            last_tick = time_currenttick();

            if (tigrClosed(screen)) { halted = true; }
            render_screen();
        }
    }
    // if (screen_used) { draw(); }
    
    storage_save();
    tigrFree(screen);
    mg_gamepads_free(&gamepads);
    saudio_shutdown();
    printf("\nR0=%03X R1=%03X R2=%03X R3=%03X\n", regs[0], regs[1], regs[2], regs[3]);
    return 0;
}

