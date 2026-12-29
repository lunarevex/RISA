MARK start_bios.
    SETC R1 hello_world. CALL print.

MARK post.
    SETC R1 pre_text. CALL print.
    SETC R3 4095.
    LOOP.
    SUBC R3 1.
    ENNZ R3.
    SETC R1 post_text. CALL print.
    CALL kernel_handoff.

// Give it to the kernel
MARK kernel_handoff.
    SETC R1 kernel_text. CALL print.
    SETC R0 0.
    PUSH R0.
    RETN.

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