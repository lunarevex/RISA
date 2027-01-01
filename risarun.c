/*
RISARUN-2
NOTE: THIS IS THE DISPLAY VERSION THAT CONTAINS TIGR FOR A DISPLAY!

@ Regiel Glenn Salac / Lunarevex

Compared to RISACOM-1 that did everything, the job has now been divided between 3 components:
1. RASM.c / RASM.h (Translator: takes in .r file/s and converts them into 12-bit words)
    NOTE: RASM.c was mostly made by an LLM (similar to RISACOM-1, I don't like writing lexers and parsers)
2. RISACOM.c (Hex output: Reads a .r file, calls RASM, and outputs a .hex file for Logisim)
3. RISARUN.c (vCPU/Runner: Reads a .r file, calls RASM, and executes the instructions in a display via TIGR)

ISA.h just holds the opcodes and memory addresses for RASM and RISARUN.
*/

#define _POSIX_C_SOURCE 200809L // just in case someone compiles using -std=c11

#include <stdbool.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "isa.h"
#include "rasm.h"
#include "tigr.h"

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

// TIMER + Halt
struct timespec elapsed_time;
long end_time = 0;

bool halted = false;

// Hardware Interrupts
long interrupt_next_tick = 0;
bool am_i_dnd = true;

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

/*
void draw(void) {
    for (int i = 0; i < 1024; i++) {
        printf("\033[4%dm  ", screen[i]);
        if (i % 32 == 31) printf("\033[0m\n");
    }
}
*/

long time_currenttick(void) {
    clock_gettime(CLOCK_MONOTONIC, &elapsed_time);
    return (elapsed_time.tv_sec * 100) + (elapsed_time.tv_nsec / 10000000);
}

int main(int argc, char *argv[]){
    // WINDOW SHENANIGANS
    screen = tigrWindow(256, 256, "R Operating System", TIGR_3X | TIGR_RETINA);

    // uint16_t origin[] = { BOOTROM, KERNEL, 0x400, 0x800, 0xA00, 0xC00 };
    // int size[] =        { 240,     1024,   1024,  512,   512,   512 };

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
                if (next_bank < num_banks && next_bank != cur_banks) {
                    memcpy(banks[cur_banks], &mem[PROGRAM], BANKSIZE * sizeof(uint16_t));
                    memcpy(&mem[PROGRAM], banks[next_bank], BANKSIZE * sizeof(uint16_t));
                    cur_banks = next_bank;
                }
            }
            else if (address < PROGRAM) {
                if (!bios_kernel_access) {
                    fprintf(stderr, "Kernel is write-protected, check your STORE commands.\n");
                    halted = true;
                }
                mem[address] = regs[rd];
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
            else { regs[rd] = mem[load_address]; }
            break;

        default:
            printf("Unknown instruction %03X\n", instruction);
            halted = true;
            break;
        }
        regs[rd] &= WORDMASK;

        static int tick_div = 0;
        if (++tick_div >= 500) {
            tick_div = 0;
            if (tigrClosed(screen)) { halted = true; }
            render_screen();
        }
    }
    // if (screen_used) { draw(); }
    
    tigrFree(screen);
    printf("\nR0=%03X R1=%03X R2=%03X R3=%03X\n", regs[0], regs[1], regs[2], regs[3]);
    return 0;
}

