/*
RISARUN-1

@ Regiel Glenn Salac / Lunarevex

Compared to RISACOM-1 that did everything, the job has now been divided between 3 components:
1. RASM.c / RASM.h (Translator: takes in .r file/s and converts them into 12-bit words)
    NOTE: RASM.c was mostly made by an LLM (similar to RISACOM-1, I don't like writing lexers and parsers)
2. RISACOM.c (Hex output: Reads a .r file, calls RASM, and outputs a .hex file for Logisim)
3. RISARUN_OLD.c (vCPU/Runner: Reads a .r file, calls RASM, and executes the instructions)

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

uint16_t mem[MEMSIZE];
uint16_t regs[4];
uint16_t PC = BOOTROM, SP = BOOTROM;

uint8_t screen[1024];
int pixel_pos;
bool screen_used = false;  

struct timespec elapsed_time;
long end_time = 0;

bool halted = false;

void push(uint16_t value) {
    SP = (SP - 1) & WORDMASK;
    if (SP < PROGRAM) {
        fprintf(stderr, "Stack overflow\n");
        halted = true;
        return;
    }
    mem[SP] = value;
}

uint16_t pop(void) {
    uint16_t value = mem[SP];
    SP = (SP + 1) & WORDMASK;
    return value;
}

void draw(void) {
    for (int i = 0; i < 1024; i++) {
        printf("\033[4%dm  ", screen[i]);
        if (i % 32 == 31) printf("\033[0m\n");
    }
}

long time_currenttick(void) {
    clock_gettime(CLOCK_MONOTONIC, &elapsed_time);
    return (elapsed_time.tv_sec * 100) + (elapsed_time.tv_nsec / 10000000);
}

int main(int argc, char *argv[]){
/*  
    const char *input_file = "program.r";
    if (argc > 1) input_file = argv[1];

    int bootcount = assemble(input_file, BOOTROM, &mem[BOOTROM], 240);
    PC = BOOTROM;
    if (bootcount < 0) {
        return 1;
    }
*/
    uint16_t origin[] = { BOOTROM, KERNEL, 0x400, 0x800, 0xA00, 0xC00 };
    int size[] =        { 240,     1024,   1024,  512,   512,   512 };

   if (argc < 2 || argc > 7) {
        printf("Usage: risarun ROS/bios.r ROS/kernel.r ROS/shell.r [prog2.r] [prog3.r] [prog4.r]\n");
        return 1;
    }
    for (int i = 0; i < argc - 1; i++) {
        if (assemble(argv[i + 1], origin[i], &mem[origin[i]], size[i]) < 0)
            return 1;
    }
    while (!halted) {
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
            break;
        case STORE:
            uint16_t address = regs[rs];
            uint16_t value = regs[rd];
            if (address == MMIO_TTY) { putchar(regs[rd] & 0x7F); }
            // remove later when switching away from terminal display
            else if (address == PIXEL_POS) { pixel_pos = value & 1023; }
            else if (address == PIXEL_COL) { screen[pixel_pos] = value & 7; screen_used = true; }
            else if (address == PIXEL_FAS) { screen[pixel_pos] = value & 7; pixel_pos = (pixel_pos + 1) & 1023; screen_used = true; }
            else if (address == SCREEN_CLR) { memset(screen, value & 7, sizeof(screen)); screen_used = true; }
            else if (address == MMIO_TIME) {end_time = time_currenttick() + value; fflush(stdout); }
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
                regs[rd] = 3;
                /*
                this was patchwork lol

                int c = getchar();
                if (c == EOF) halted = true;
                regs[rd] = (c == EOF) ? 0 : (c & 0x7F);
                */
            }
            else if (load_address == MMIO_TTY) {
                if (screen_used) { printf("\n"); draw(); screen_used = false; }
                fflush(stdout);
                int c = getchar();
                if (c == EOF) halted = true;
                regs[rd] = (c == EOF) ? 0 : (c & 0x7F);
            }
            else if (load_address == MMIO_RAND) { regs[rd] = rand() & WORDMASK; }
            else if (load_address == MMIO_TIME) { 
                long remaining_time = end_time - time_currenttick();
                regs[rd] = (remaining_time > 0) ? remaining_time : 0;
            }
            else { regs[rd] = mem[load_address]; }
            break;

        default:
            printf("Unknown instruction %03X\n", instruction);
            halted = true;
            break;
        }
        regs[rd] &= WORDMASK;
    }
    if (screen_used) { draw(); }

    printf("\nR0=%03X R1=%03X R2=%03X R3=%03X\n", regs[0], regs[1], regs[2], regs[3]);
    return 0;
}

