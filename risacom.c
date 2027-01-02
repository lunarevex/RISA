/*
RISACOM-3

@ Regiel Glenn Salac / Lunarevex

Compared to RISACOM-2 that only supported a single .r file, and one output.hex,
RISACOM-3 now supports multiple .r files and outputs multiple .hex files
*/

#include <stdio.h>
#include "isa.h"
#include "rasm.h"

// uint16_t words[240];
uint16_t mem[MEMSIZE];
FILE *file;

// Banks
#define MAXBANKS 16
uint16_t bank[MAXBANKS][2560];

int write_hex(char *name, uint16_t ORIGIN, uint16_t *output, int count) {
    file = fopen(name, "w");
    if (file == NULL) {
        printf("File doesn't exist");
        return 1;
    }

    fprintf(file, "v2.0 raw\n");

    for (int i = 0; i < count; i++) {
        fprintf(file, "%03X\n", output[i]);
    }
    
    fclose(file);
    return 0;
}


int main(int argc, char *argv[]) {
    if (argc < 3 || argc > MAXBANKS + 3) {
        printf("Usage: ./risacom ROS/bios.r ROS/kernel.r [extra .r files]\n");
        return 1;
    }

    // bios
    int count = assemble(argv[1], BOOTROM, &mem[BOOTROM], 240);
    if (count < 0) { return 1; }
    write_hex("bios.hex", BOOTROM, &mem[BOOTROM], count);

    // kernel
    count = assemble(argv[2], KERNEL,  &mem[KERNEL], 1024);
    if (count < 0) { return 1; }
    write_hex("kernel.hex", KERNEL, &mem[KERNEL], count);

    // program (no stack!)
    int num_banks = argc - 3;
    for (int i = 0; i < num_banks; i++) {
        count = assemble(argv[i + 3], PROGRAM, bank[i], 2560);
        if (count < 0) { return 1; }
        char name[64];
        snprintf(name, sizeof(name), "bank%d.hex", i);
        write_hex(name, PROGRAM, bank[i], count);
    }

    return 0;
}