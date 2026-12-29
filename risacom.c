/*
RISACOM-2

@ Regiel Glenn Salac / Lunarevex

Compared to RISACOM-1 that did everything, the job has now been divided between 3 components:
1. RASM.c / RASM.h (Translator: takes in .r file/s and converts them into 12-bit words)
    NOTE: RASM.c was mostly made by an LLM (similar to RISACOM-1, I don't like writing lexers and parsers)
2. RISACOM.c (Hex output: Reads a .r file, calls RASM, and outputs a .hex file for Logisim)
3. RISARUN.c (vCPU/Runner: Reads a .r file, calls RASM, and executes the instructions)

ISA.h just holds the opcodes and memory addresses for RASM and RISARUN.
*/

#include <stdio.h>
#include "isa.h"
#include "rasm.h"

uint16_t words[240];
FILE *file;

int main(int argc, char *argv[]){
    const char *input_file = "program.r";
    if (argc > 1) input_file = argv[1];
    int count = assemble(input_file, BOOTROM, words, 240);

    if (count < 0) {
        return 1;
    }

    file = fopen("output.hex", "w");
    if (file == NULL) {
        printf("File doesn't exist");
        return 1;
    }

    fprintf(file, "v2.0 raw\n");
    
    for (int i = 0; i < count; i++) {
        fprintf(file, "%03X\n", words[i]);
    }
    
    fclose(file);
    return 0;
}

