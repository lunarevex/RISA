/*
ISA.H

@ Regiel Glenn Salac / Lunarevex

This file holds the opcodes and memory addresses for RASM and RISARUN.
*/

#ifndef ISA_H
#define ISA_H

#define MEMSIZE         4096
#define WORDMASK        0xFFF

/*
RAM BUDGET
Kernel:             0x000-0x3FF
Program/s + Stack:  0x400-0xEFF
ROM:                0xF00-0xFEF
MMIO:               0xFF0-0xFFF
*/

#define KERNEL          0x000
#define PROGRAM         0x400
#define BOOTROM         0xF00
#define MMIO_TTY        0xFF0
#define MMIO_KEY        0xFF1
#define PIXEL_POS       0xFF2
#define PIXEL_COL       0xFF3
#define PIXEL_FAS       0xFF4
#define SCREEN_CLR      0xFF5
#define MMIO_RAND       0xFF6
#define MMIO_TIME       0xFF7
#define BANK_SEL        0xFF8

/*
Planned Budget Remaining:
0xFF9   AUDIO
0xFFA   CONTROLLER/GAMEPAD
0xFFB   STORAGE SECTOR
0xFFC   STORAGE OFFSET
0xFFD   STORAGE DATA
0xFFE   EXPANSION INDEX
0xFFF   EXPANSION DATA
*/

typedef enum {
    OPCORE = 0x0,   STORE = 0x1,    JUMP = 0x2, CALL = 0x3,
    BEQ = 0x4,      BNE = 0x5,      BLT = 0x6,  BGT = 0x7,
    OPALU = 0x8,    ADDC = 0x9,     ANDC = 0xA, OROC = 0xB,
    LOHI = 0xC,     LOAD = 0xD
} OPCODES;

typedef enum {
    HALT = 0x0, RETURN = 0x1, PUSH = 0x2,
    DNDI = 0x3, ENDI = 0x4                  // DNDI and ENDI are currently not in Logisim
} COREOP;

typedef enum {
    ADDN = 0x0, SUBN = 0x1, ANDN = 0x2, ORON = 0x3,
    XORN = 0x4, SHIL = 0x5, SHIR = 0x6, POPO = 0x7,
} ALUOP;

#endif