/*
RASM-1

@

Compared to RISACOM-1 that did everything, the job has now been divided between 3 components:
1. RASM.c / RASM.h (Translator: takes in .r file/s and converts them into 12-bit words)
    NOTE: RASM.c was mostly made by an LLM (similar to RISACOM-1, I don't like writing lexers and parsers)
2. RISACOM.c (Hex output: Reads a .r file, calls RASM, and outputs a .hex file for Logisim)
3. RISARUN.c (vCPU/Runner: Reads a .r file, calls RASM, and executes the instructions)

ISA.h just holds the opcodes and memory addresses for RASM and RISARUN.
*/


#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "isa.h"
#include "rasm.h"

#define MAX_TOKENS 6
#define NAME_LEN   32
#define MAX_NAMES  256
#define MAX_DEPTH  32
#define TEXT_LEN   128

typedef struct {
    char tok[MAX_TOKENS][NAME_LEN];
    int count;
    int line;
    char text[TEXT_LEN];
    int has_text;
} Statement;

typedef struct { char name[NAME_LEN]; int index; } Label;

typedef enum { FIX_OFF6, FIX_OFF8, FIX_ADDR, FIX_RET_ADDR } FixKind;
typedef struct { char name[NAME_LEN]; int index, line; FixKind kind; } Fixup;

typedef struct {
    uint16_t *out;
    int capacity, count;
    uint16_t origin;
    int line, failed;
    Label labels[MAX_NAMES];  int nlabels;
    Fixup fixups[MAX_NAMES];  int nfixups;
    int ifs[MAX_DEPTH];       int nifs;
    int loops[MAX_DEPTH];     int nloops;
} Asm;

static void error(Asm *a, const char *msg, const char *what)
{
    if (!a->failed)
        fprintf(stderr, "Line %d: %s%s%s\n", a->line, msg,
                what ? ": " : "", what ? what : "");
    a->failed = 1;
}

static void emit(Asm *a, int word)
{
    if (a->count >= a->capacity) { error(a, "program too large", NULL); return; }
    a->out[a->count++] = word & WORDMASK;
}

static void emit_r(Asm *a, int op, int rd, int rs, int sub)
{
    emit(a, (op << 8) | (rd << 6) | (rs << 4) | sub);
}

static void emit_i(Asm *a, int op, int rd, int imm6)
{
    emit(a, (op << 8) | (rd << 6) | (imm6 & 0x3F));
}


static int reg(Asm *a, const char *s)
{
    if (s[0] == 'R' && s[1] >= '0' && s[1] <= '3' && s[2] == '\0')
        return s[1] - '0';
    error(a, "invalid register", s);
    return 0;
}

static int is_number(const char *s)
{
    char *end;
    strtol(s, &end, 0);
    return end != s && *end == '\0';
}

static int number(Asm *a, const char *s, long min, long max)
{
    long v = is_number(s) ? strtol(s, NULL, 0) : 0;
    if (!is_number(s))          error(a, "expected a number", s);
    else if (v < min || v > max) error(a, "number out of range", s);
    return (int)v;
}

static void patch_offset(Asm *a, int at, int target, int bits)
{
    int off = target - (at + 1);
    int limit = 1 << (bits - 1);
    if (off < -limit || off >= limit) { error(a, "jump is too far", NULL); return; }
    a->out[at] |= off & ((1 << bits) - 1);
}

static void add_fixup(Asm *a, const char *name, FixKind kind)
{
    if (a->nfixups >= MAX_NAMES) { error(a, "too many label uses", NULL); return; }
    Fixup *f = &a->fixups[a->nfixups++];
    strcpy(f->name, name);
    f->index = a->count; 
    f->line = a->line;
    f->kind = kind;
}

static int find_label(const Asm *a, const char *name)
{
    for (int i = 0; i < a->nlabels; i++)
        if (strcmp(a->labels[i].name, name) == 0) return i;
    return -1;
}

static void define_label(Asm *a, const char *name)
{
    if (is_number(name))              error(a, "label cannot be a number", name);
    else if (find_label(a, name) >= 0) error(a, "label defined twice", name);
    else if (a->nlabels >= MAX_NAMES)  error(a, "too many labels", NULL);
    else {
        strcpy(a->labels[a->nlabels].name, name);
        a->labels[a->nlabels++].index = a->count;
    }
}

static void resolve_fixups(Asm *a)
{
    for (int i = 0; i < a->nfixups && !a->failed; i++) {
        Fixup *f = &a->fixups[i];
        int label = find_label(a, f->name);
        a->line = f->line;
        if (label < 0) { error(a, "unknown label", f->name); return; }

        int target = a->labels[label].index;
        if (f->kind == FIX_ADDR || f->kind == FIX_RET_ADDR) {
            int addr = (f->kind == FIX_RET_ADDR) ? (a->origin + f->index + 7) & WORDMASK : (a->origin + target) & WORDMASK;
            a->out[f->index]     |= addr >> 6;
            a->out[f->index + 1] |= addr & 0x3F;
        } else {
            patch_offset(a, f->index, target, f->kind == FIX_OFF6 ? 6 : 8);
        }
    }
}

static void jump_to(Asm *a, int word, const char *dest, int bits)
{
    int limit = 1 << (bits - 1);
    if (is_number(dest)) {
        word |= number(a, dest, -limit, limit - 1) & ((1 << bits) - 1);
    } else {
        add_fixup(a, dest, bits == 6 ? FIX_OFF6 : FIX_OFF8);
    }
    emit(a, word);
}

typedef enum {
    F_NONE,     /* HALT            */
    F_PUSH,     /* PUSH Rs         */
    F_POP,      /* POPO Rd         */
    F_RR,       /* ADDN Rd Rs      */
    F_SIMM,     /* ADDC Rd -32..31 */
    F_UIMM,     /* OROC Rd 0..63   */
    F_JUMP,     /* JUMP dest       */
    F_BRANCH    /* YEQL Rd dest    */
} Format;

static const struct { const char *name; Format fmt; int op, sub; } table[] = {
    {"HALT", F_NONE,   OPCORE, HALT},
    {"RETN", F_NONE,   OPCORE, RETURN},
    {"PUSH", F_PUSH,   OPCORE, PUSH},
    {"DNDI", F_NONE,   OPCORE, DNDI},
    {"ENDI", F_NONE,   OPCORE, ENDI},

    {"POPO", F_POP,    OPALU,  POPO},
    {"STOR", F_RR,     STORE, 0},
    {"LOAD", F_RR,     LOAD, 0},

    {"ADDN", F_RR,     OPALU,  ADDN},
    {"SUBN", F_RR,     OPALU,  SUBN},
    {"ANDN", F_RR,     OPALU,  ANDN},
    {"ORON", F_RR,     OPALU,  ORON},
    {"XORN", F_RR,     OPALU,  XORN},
    {"SHIL", F_RR,     OPALU,  SHIL},
    {"SHIR", F_RR,     OPALU,  SHIR},

    {"ADDC", F_SIMM,   ADDC, 0},
    {"ANDC", F_UIMM,   ANDC, 0},
    {"OROC", F_UIMM,   OROC, 0},

    {"LOHI", F_UIMM,   LOHI, 0},
    {"JUMP", F_JUMP,   JUMP, 0},
    {"CALL", F_JUMP,   CALL, 0},
    
    {"YEQL", F_BRANCH, BEQ,  0},
    {"NEQL", F_BRANCH, BNE,  0},
    {"LESS", F_BRANCH, BLT,  0},
    {"GRET", F_BRANCH, BGT,  0},
};

static const int operand_count[] = {0, 1, 1, 2, 2, 2, 1, 2};
static void set_const(Asm *a, int rd, const char *value);

static int basic(Asm *a, const Statement *s)
{
    for (size_t i = 0; i < sizeof table / sizeof table[0]; i++) {
        if (strcmp(s->tok[0], table[i].name) != 0) continue;

        Format fmt = table[i].fmt;
        int op = table[i].op, sub = table[i].sub;
        if (s->count - 1 != operand_count[fmt]) {
            error(a, "wrong number of operands", s->tok[0]);
            return 1;
        }
        const char *x = s->tok[1], *y = s->tok[2];

        switch (fmt) {
        case F_NONE: emit_r(a, op, 0, 0, sub); break;
        case F_PUSH: emit_r(a, op, 0, reg(a, x), sub); break;
        case F_POP:  emit_r(a, op, reg(a, x), 0, sub); break;
        case F_RR:   emit_r(a, op, reg(a, x), reg(a, y), sub); break;
        case F_SIMM: emit_i(a, op, reg(a, x), number(a, y, -32, 31)); break;
        case F_UIMM: emit_i(a, op, reg(a, x), number(a, y, 0, 63)); break;
        case F_JUMP: {
            if (is_number(x)) { jump_to(a, op << 8, x, 8); }
            else if (op == JUMP) {
                set_const(a, 0, x);
                emit_r(a, OPCORE, 0, 0, PUSH);
                emit_r(a, OPCORE, 0, 0, RETURN);
            }
            else {
                add_fixup(a, x, FIX_RET_ADDR);
                emit_i(a, LOHI, 0, 0);
                emit_i(a, OROC, 0, 0);
                emit_r(a, OPCORE, 0, 0, PUSH);
                set_const(a, 0, x);
                emit_r(a, OPCORE, 0, 0, PUSH);
                emit_r(a, OPCORE, 0, 0, RETURN);
            }
            break;
        }
        case F_BRANCH:
            int word = (op << 8) | (reg(a, x) << 6);
            if (is_number(y)) {
                jump_to(a, word, y, 6);
            }
            else {
                emit(a, word | 1);
                emit(a, (JUMP << 8) | 1);
                jump_to(a, JUMP << 8, y, 8);
            }
            // jump_to(a, (op << 8) | (reg(a, x) << 6), y, 6);
            break;
        }
        return 1;
    }
    return 0;
}


static void set_const(Asm *a, int rd, const char *value)
{
    int v = 0;
    if (is_number(value)) v = number(a, value, -2048, 4095) & WORDMASK;
    else add_fixup(a, value, FIX_ADDR);
    emit_i(a, LOHI, rd, v >> 6);
    emit_i(a, OROC, rd, v & 0x3F);
}

static int branch_for(Asm *a, const char *cond)
{
    if (strcmp(cond, "YEQL") == 0) return BEQ;
    if (strcmp(cond, "NEQL") == 0) return BNE;
    if (strcmp(cond, "LESS") == 0) return BLT;
    if (strcmp(cond, "GRET") == 0) return BGT;
    error(a, "unknown condition", cond);
    return BEQ;
}

static void end_loop(Asm *a, int op, int rd)
{
    if (a->nloops == 0) { error(a, "loop end without LOOP", NULL); return; }
    int target = a->loops[--a->nloops];

    if (target - (a->count + 1) >= -32) {     
        emit_i(a, op, rd, target - (a->count + 1));
    } else {                                 
        emit_i(a, op, rd, 1);                 
        emit(a, (JUMP << 8) | 1);           
        int at = a->count;
        emit(a, JUMP << 8);
        if (!a->failed) patch_offset(a, at, target, 8);
    }
}

static int shortcut(Asm *a, const Statement *s)
{
    const char *m = s->tok[0], *x = s->tok[1], *y = s->tok[2];
    int n = s->count - 1;

#define IS(name, operands) (strcmp(m, name) == 0 && n == (operands))
    if (IS("MARK", 1))      define_label(a, x);
    else if (IS("SETC", 2)) set_const(a, reg(a, x), y);
    else if (IS("CLER", 1)) emit_i(a, ANDC, reg(a, x), 0);
    else if (IS("JREG", 1)) {
        emit_r(a, OPCORE, 0, reg(a, x), PUSH);
        emit_r(a, OPCORE, 0, 0, RETURN);
    }
    else if (IS("SUBC", 2)) emit_i(a, ADDC, reg(a, x), -number(a, y, -31, 32));
    else if (IS("COPY", 2)) {                
        int rd = reg(a, x), rs = reg(a, y);
        if (rd != rs) {
            emit_i(a, ANDC, rd, 0);
            emit_r(a, OPALU, rd, rs, ADDN);
        }
    }
    else if (IS("NEGT", 1) || IS("PRNT", 1)) {
        int r = reg(a, x);
        int t = (r == 3) ? 2 : 3;              
        emit_r(a, OPCORE, 0, t, PUSH);
        set_const(a, t, m[0] == 'N' ? "0xFFF" : "0xFF0");
        if (m[0] == 'N') {                     
            emit_r(a, OPALU, r, t, XORN);
            emit_i(a, ADDC, r, 1);
        } else {
            emit_r(a, STORE, r, t, 0);
        }
        emit_r(a, OPALU, t, 0, POPO);
    }
    else if (IS("DOIF", 2)) {                 
        int op = branch_for(a, x);
        if (a->nifs >= MAX_DEPTH) { error(a, "DOIF nested too deep", NULL); return 1; }
        emit_i(a, op, reg(a, y), 1);        
        a->ifs[a->nifs++] = a->count;
        emit(a, JUMP << 8);                
    }
    else if (IS("ENDN", 0)) {
        if (a->nifs == 0) error(a, "ENDN without DOIF", NULL);
        else {
            int at = a->ifs[--a->nifs];
            if (!a->failed) patch_offset(a, at, a->count, 8);
        }
    }
    else if (IS("LOOP", 0)) {
        if (a->nloops >= MAX_DEPTH) error(a, "LOOP nested too deep", NULL);
        else a->loops[a->nloops++] = a->count;
    }
    else if (IS("ENZO", 1)) end_loop(a, BEQ, reg(a, x));
    else if (IS("ENNZ", 1)) end_loop(a, BNE, reg(a, x));
    else if (IS("ENNG", 1)) end_loop(a, BGT, reg(a, x));
    else if (IS("ENNL", 1)) end_loop(a, BLT, reg(a, x));
    else return 0;
#undef IS
    return 1;
}


/* ---------- lexer ---------- */

/* Reads the rest of a "quoted string". Supports \n, \" and \\. */
static int read_string(Asm *a, FILE *f, Statement *s, int line)
{
    int c, len = 0;
    a->line = line;
    if (s->has_text) { error(a, "only one string per statement", NULL); return 0; }

    while ((c = fgetc(f)) != '"') {
        if (c == '\\') {
            c = fgetc(f);
            if (c == 'n') c = '\n';
            else if (c != '"' && c != '\\') { error(a, "unknown escape in string", NULL); return 0; }
        } else if (c == EOF || c == '\n') {
            error(a, "string is missing its closing quote", NULL);
            return 0;
        }
        if (len >= TEXT_LEN - 1) { error(a, "string is too long", NULL); return 0; }
        s->text[len++] = (char)c;
    }
    s->has_text = 1;
    return 1;
}

/*
 * Reads one statement. Spaces, tabs, newlines and commas separate tokens,
 * '.' ends the statement, "//" comments out the rest of a line, and the
 * word TO is ignored. Returns 0 at end of file or on error.
 */
static int next_statement(Asm *a, FILE *f, Statement *s, int *line)
{
    int c, len = 0;
    memset(s, 0, sizeof *s);

    for (;;) {
        c = fgetc(f);
        if (c == '"') {
            if (len > 0) { s->count++; len = 0; }
            if (s->count == 0) s->line = *line;
            if (!read_string(a, f, s, *line)) return 0;
            continue;
        }
        if (c == '/') {
            if (fgetc(f) != '/') { a->line = *line; error(a, "unexpected '/'", NULL); return 0; }
            while ((c = fgetc(f)) != EOF && c != '\n') {}
        }

        if (c == EOF || c == '.' || c == ',' || c == ' ' ||
            c == '\t' || c == '\r' || c == '\n') {
            if (len > 0) {                       /* finish the token */
                if (strcmp(s->tok[s->count], "TO") == 0)
                    memset(s->tok[s->count], 0, NAME_LEN);
                else
                    s->count++;
                len = 0;
            }
            if (c == '\n') (*line)++;
            if (c == '.') return 1;
            if (c == EOF) {
                if (s->count || s->has_text) { a->line = s->line; error(a, "missing '.' at end of file", NULL); }
                return 0;
            }
            continue;
        }

        if (s->count == 0 && len == 0) s->line = *line;
        if (s->count >= MAX_TOKENS || len >= NAME_LEN - 1) {
            a->line = *line;
            error(a, "statement or word too long (missing '.'?)", NULL);
            return 0;
        }
        s->tok[s->count][len++] = (char)c;
    }
}


/* TEXT "...": one word per character, then a 000 to mark the end. */
static void text_data(Asm *a, const Statement *s)
{
    if (s->count != 1 || !s->has_text) {
        error(a, "usage is TEXT \"...\".", NULL);
        return;
    }
    for (const char *p = s->text; *p; p++) {
        if (*p & 0x80) { error(a, "string must be plain ASCII", NULL); return; }
        emit(a, *p);
    }
    emit(a, 0);
}

static void statement(Asm *a, const Statement *s)
{
    if (s->count == 0 && !s->has_text) return;
    a->line = s->line;
    if (strcmp(s->tok[0], "TEXT") == 0) { text_data(a, s); return; }
    if (s->has_text) { error(a, "a string is only allowed after TEXT", NULL); return; }
    if (!basic(a, s) && !shortcut(a, s))
        error(a, "unknown instruction or wrong operands", s->tok[0]);
}

int assemble(const char *filename, uint16_t origin,
             uint16_t *out, int capacity)
{
    FILE *f = fopen(filename, "r");
    if (f == NULL) {
        fprintf(stderr, "Cannot open %s\n", filename);
        return -1;
    }

    Asm a = {0};
    a.out = out;
    a.capacity = capacity;
    a.origin = origin;

    Statement s;
    int line = 1;
    while (!a.failed && next_statement(&a, f, &s, &line))
        statement(&a, &s);
    fclose(f);

    if (!a.failed && a.nifs)   error(&a, "DOIF without ENDN", NULL);
    if (!a.failed && a.nloops) error(&a, "LOOP without an end", NULL);
    if (!a.failed) resolve_fixups(&a);

    return a.failed ? -1 : a.count;
}