SETC R1 design1.    CALL print.
SETC R1 banner.     CALL print.
SETC R1 design2.    CALL print.
SETC R1 kernel_msg. CALL print.

MARK buffer.
    // finally used random
    SETC R1 0xFF6.  LOAD R0 R1.
    SETC R1 0xFF2.  STOR R0 R1.

    // here too
    SETC R1 0xFF6.  LOAD R0 R1.
    ANDC R0 7.
    SETC R1 0xFF3.  STOR R0 R1.

    // 20ms
    SETC R1 0xFF7.  SETC R0 2. STOR R0 R1.
MARK sparkle_wait.
    LOAD R0 R1.     NEQL R0 sparkle_wait.

    SETC R1 0xFF1.  LOAD R0 R1.  ANDC R0 1. YEQL R0 buffer.
    SETC R1 0xFF0.  LOAD R0 R1.
    SETC R2 113.    SUBN R2 R0.  YEQL R2 back_to_kernel.        // 'q'
    JUMP buffer.


MARK back_to_kernel.
    SETC R0 0.
    SETC R1 0xFF5.
    STOR R0 R1.

    SETC R1 bye_msg.
    CALL print.
    SETC R0 0.
    JREG R0.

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

MARK design1.
TEXT "\n==================================\n".
MARK design2.
TEXT "\n==================================\n".
MARK banner.
TEXT "\nHAPPY NEW YEAR 2027!\n   FROM THE R OPERATING SYSTEM\n".
MARK kernel_msg.
TEXT "\nPress q to return to kernel.\n".

MARK bye_msg.
TEXT "Returning to the kernel...\n".
