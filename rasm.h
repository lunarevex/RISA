#ifndef RASM_H
#define RASM_H
#include <stdint.h>

int assemble(const char *filename, uint16_t origin, uint16_t *out, int capacity);

#endif