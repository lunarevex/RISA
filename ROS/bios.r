MARK start_bios.
    SETC R0 2.      SETC R1 0xFF1.      STOR R0 R1.     // TTY color selector
    SETC R1 hello_world. CALL print.

MARK pre.
    SETC R1 pre_text. CALL print.

// clear screen (redundant for now)
// SETC R1 0xFF5.
// SETC R0 0. STOR R0 R1.

SETC R1 0xFF7.
SETC R0 200. STOR R0 R1.     // 2 seconds
MARK wait.
    LOAD R0 R1.
    NEQL R0 wait.

MARK post.
    SETC R1 post_text. CALL print.

// Give it to the kernel
MARK kernel_handoff.
    SETC R1 kernel_text. CALL print.
    SETC R0 0. JREG R0.

// Print (always below everything)
MARK print.
    SETC R2 0xFF0.
MARK next.
    LOAD R0 R1.
    YEQL R0 done.
    STOR R0 R2.
    ADDC R1 1.
    JUMP next.
MARK done.
    RETN.

MARK hello_world. TEXT "BIOS Initialized. HELLO WORLD!\n".
MARK pre_text. TEXT "Running POST...".
MARK post_text. TEXT " POST complete!\n".
MARK kernel_text. TEXT "Kernel booted, running handshake...\n".