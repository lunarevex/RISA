# RISA | Version 2
**A 12-bit custom stack that contains the RGMS-2000v2 CPU along with a custom ISA, a hex output assembler (RISACOM), a virtual CPU runner (RISARUN), and a custom programming language (R) alongside its own custom BIOS, kernel, and a basic shell program.**

![CPU1](./Screenshots/CPU1.png)
> ^ One area of the CPU!

## TABLE OF CONTENTS
- [What is it?](#risa--what-is-it)
- [Instruction Set Architecture](#risa--instruction-set-architecture)
  - [ISA](#--isa)
  - [OPCODE List](#--opcode-list)
- [Limitations](#risa--limitations)
- [Memory Map](#risa--memory-map)
- [Requirements + How to Use](#risa--requirements--how-to-use)
- [R Programming Language](#r-programming-language)
  - [Rules](#rules)
  - [Documentation](#documentation)
- [Screenshots](#screenshots)
  - [CPU](#cpu-logisim)
  - [ROS](#r-operating-system)
  - [R](#r-programming-language-1)

## RISA | What is it?
This ISA contains 12-bit words and instructions, 4 general registers (R0-R3), a dedicated register for both the Program Counter and Stack Pointer. It also contains its own memory-mapped I/O (MMIO) at 0xFF0-0xFFF (though 0xFF9 onwards is unused), alongside a 4096-word address space (unified memory).

## RISA | Instruction Set Architecture
- Reset: R0-R3 is 000, PC = F00 (ROM-exclusive address), SP = F00, and NOT HALT.
- All offsets (6-bit for branches and 8-bit for JUMP and CALL) are signed from the next instruction
- 6-bit immediates are signed only for ADD (unsigned for AND, OR, and LOAD HIGH)
- GRET and LESS uses Rd as signed.
- In the actual CPU, each instruction takes 4 clock cycles.
- Bitshift instructions (SHIL, SHIR) both replace the new values with zero.

### - **ISA:**
| Bit | Purpose |
| :---: | :---: |
| 11, 10, 9, 8  | OPERATION CODE
| 7, 6   | REGISTER DESTINATION
| 5, 4   | REGISTER SOURCE
| 3, 2, 1, 0   | SUB-OPERATION

> (6-bit immediate uses Bit 5-0, 8-bit offset uses Bit 7-0)

### - **OPCODE List:**
> NOTE: For the code side, check out the Documentation as it has extra convenient commands.

| OPCODE (11-8) | Purpose | Extra |
| :---: | :---: | :---: |
| 0 | CORE/SYSTEM OPERATIONS | [SUBOP: 0 - HALT, 1 - RETURN (POP into PC), 2 - PUSH (SP = SP - 1 and memory[SP] = Rs), 3 - DNDI (DND INTERRUPT ON), 4 - ENDI (END INTERRUPT)]
| 1 | STORE | memory[Rs] = Rd
| 2 | JUMP | Jumps into a specific 8-bit offset
| 3 | CALL | SP = SP -1 and memory[SP] = next instruction address then PC = PC + offset
| 4 | YEQL | Branch if Rd = 0
| 5 | NEQL | Branch if Rd != 0
| 6 | LESS | Branch if Rd < 0
| 7 | GRET | Branch if Rd > 0
| 8 | ARITHMETIC OPERATIONS | [SUBOP: 0 - ADD, 1 - SUBTRACT, 2 - AND, 3 - OR, 4 - XOR, 5 - SHL, 6 - SHR, 7 - POP (Rd = memory[SP] then SP = SP + 1)]
| 9 | ADDC | ADD Immediate
| A | ANDC | AND Immediate
| B | OROC | OR immediate
| C | LOHI | Load High Value (using 6-bit immediate, use OR for lower value)
| D | LOAD | Rd = memory[Rs]
| E-F | Unused

> NOTE: As of v2.04, DNDI and ENDI is not in the Logisim Circuit!

## RISA | Limitations
> 1. RISARUN currently only works reliably on Linux (where I tested it) or anything similar that also uses POSIX timers and ANSI colors for the terminal. I have NOT tested it for Windows nor MacOS.
> 2. risacom.c only assembles for ROM right now (0xF00, 240 words). That also means multiple .r files isn't supported (yet)
> 3. Not necessarily a limitation, but currently rasm.c was written by an LLM. I am planning to rewrite it on my own, but as of now that means I don't 100% understand it.
> 4. The Logisim circuit is now OUTDATED at the moment as it doesn't contain 0xFF4-0xFF7 yet. I currently have no plans on touching the circuit as I am focused on the vCPU/OS side.
> 5. Not necessarily a limitation, but the hardware interrupt is hardcoded to be at 0x010 and fires every 50ms.
> 6. [starting v2.04] You cannot use STORE in the kernel's memory address (0x000-0x3FF) unless ran from the BIOS (bios.r) or the kernel itself (kernel.r).

## RISA | Memory Map
> NOTE: This is simply the general map, look into the specific .r code (or check out isa.h) for specific mapping of that range.

| Memory Address Range | Amount | Purpose |
| :---: | :---: | :---:|
| 0x000-0x3FF | 1024  | Kernel RAM |
| 0x400-0xDFF | 2560 | Bank Switch Allocation (for up to 16 programs)
| 0xE00-0xEFF | 256 | Stack (the kernel, along with each bank, has their own unique stack here)|
| 0xF00-0xFEF | 240 | ROM |
| 0xFF0-0xFFF | 16  | MMIO (check below) |

| MMIO | Command | Description |
| :---: | :---: | :---: |
| 0xFF0 | TTY | Write prints to TTY (ASCII 12 write \f which is clear TTY) / Read checks for key pressed 
| 0xFF1 | Keyboard | Read for status (Bit 0 = waiting for a key / Bit 1 = 'Is it ready to print?') / Write to send a 3-bit color for the display TTY
| 0xFF2 | Pixel Position | (y*64 + x)
| 0xFF3 | MMIO (Pixel Color) | Uses 3-bit RGB Color (4 - R, 2 - B, 1 - G)
| 0xFF4 | MMIO (Fast Pixel Color)** | Pixel Color but it also moves to another position in a single MMIO
| 0xFF5 | Clear Screen | The value you give is the color it'll reset to
| 0xFF6 | Random | Reads a random 12-bit number
| 0xFF7 | Time | Write to start / Read to check ticks left, 1 tick is 10ms
| 0xFF8 | Bank Select | Read returns the current bank being used / Write has 16 available banks each program can latch onto worth 2560 instructions
| 0xFF9-0xFFF | Unused |

> **I've made this work but it is currently unused in the ROS files.


## RISA | Requirements + How to Use
### NEW VERSION - Uses TIGR, display works
> Requirements:
> - gcc (or any C compiler)
> - Logisim-evo (optional, only for the .circ and to test the output.hex).
> - TIGR-related stuff (these are the package names in Fedora): mesa-libGLU-devel mesa-libGL-devel libX11-devel

> Build Risacom: gcc risacom.c rasm.c -o risacom

> Make a .hex output (make sure the directory is the same as risacom's location): ./risacom [.r file location]
---
> Build Risarun (New Display Version): gcc -Wall rasm.c risarun.c tigr.c -o risarun -lGLU -lGL -lX11

> Run ROS (make sure the directory is the same as risarun's location): ./risarun ROS/bios.r ROS/kernel.r ROS/shell.r ROS/timer.r ROS/newyear.r 

> *NOTE: Only the kernel.r file is strictly required for ROS to work. Any other programs uses one of 16 slots in the bank. Adding shell.r, timer.r, and newyear.r means 3 slots are being used.


### OLD VERSION - Display doesn't work
> Requirements:
> - gcc (or any C compiler)
> - Logisim-evo (optional, only for the .circ and to test the output.hex).

> Build Risarun: gcc -Wall risarun_old.c rasm.c -o risarun_old

> Build Risacom: gcc risacom.c rasm.c -o risacom

> Make a .hex output (make sure the directory is the same as risacom's location): ./risacom [.r file location]

> To run the old ROS: ./risarun_old ROS_202/bios.r ROS_202/kernel.r ROS_202/shell.r ROS_202/program.r

> NOTE: ROS supports up to 2 more programs (.r files), to run them, just add more .r files after program.r. Though do note that these only have a budget of 512 addresses like program.r, compared to shell.r having 1024.

# R Programming Language
## Rules
1. // are for comments.
2. Each statement must end in a period (.). Line breaks are allowed. Using , (e.g. ADDC R1, 1) is also fine.
3. Instructions and registers must be in uppercase.
4. Numbers can be decimal or hex (0xFF0). The word TO is optional (usually used for SETC and COPY).
5. PRNT and NEGT temporarily use a separate register and a stack.
6. When using TEXT, \n means newline.
7. JUMP and CALL automatically expand to a full 12-bit address if needed. No more annoying jump is too long errors...

## Documentation
### Language-specific (convenience/QoL):
| Command | Description |
|:---:|:---:|
SETC Rd immediate. | 	[Sets a register into any 12-bit number or a label's address]
COPY Rd Rs. |		[Copies Rs into Rd / Rd = Rs]
CLER Rd. |		[Clears Rd into 0]

### Language-specific (Arithmetic):
| Command | Description |
|:---:|:---:|
SUBC Rd immediate. |	[Rd = Rd - immediate (a value between -31 to +32)]
NEGT Rd. |		[Rd = -Rd]

### Language-specific (Labels and Text):
| Command | Description |
|:---:|:---:|
PRNT Rd. |		[Prints Rd as a character]
MARK name. |	[Names a label, not an instruction]
TEXT "[text]" | [Creates a text/string]

### Language-specific (If statement and conditional loops):

| Command | Description |
|:---:|:---:|
DOIF condition Rd. ... ENDN. |   	[Runs if true. condition = YEQL, NEQL, LESS, GRET]
LOOP. ... ENZO Rd. |        	[Repeat while Rd == 0]
LOOP. ... ENNZ Rd.  |      	[Repeat while Rd != 0]
LOOP. ... ENNG Rd.   |     	[Repeat while Rd > 0]
LOOP. ... ENNL Rd.    |    	[Repeat while Rd < 0]


### Core/System Operations:
| Command | Description |
|:---:|:---:|
HALT. |		[Halts the entire program]

### Memory Control:
| Command | Description |
|:---:|:---:|
STOR Rd Rs. |		[Stores into a memory address / memory[Rs] = Rd]
LOAD Rd Rs. |		[Loads a memory address / Rd = memory[Rs]]
JUMP destination. |	[Jumps into a specific 8-bit offset or a label]
JREG Rd. | [Jumps directly to the 12-bit address stored in Rd]

### Branch Control (compared to zero, jumps to specific 6-bit offset or a label):
| Command | Description |
|:---:|:---:|
GRET Rd offset. | Moves a 6-bit offset if Rd > 0
LESS Rd offset. | Moves a 6-bit offset if Rd < 0
YEQL Rd offset. | Moves a 6-bit offset if Rd = 0
NEQL Rd offset. | Moves a 6-bit offset if Rd != 0

### Arithmetic:
| Command | Description |
|:---:|:---:|
ADDN Rd Rs. / ADDC Rd immediate. | 	[Add another register (N) or an immediate (C) to a register]
SUBN Rd Rs. | 				[Subtract a register to another register]
ANDN Rd Rs. / ANDC Rd immediate. | 	[AND another register (N) or an immediate (C) to a register]
ORON Rd Rs. / OROC Rd immediate. | 	[OR another register (ON) or an immediate (OC) to a register]
XORN Rd Rs. | 				[XOR a register to another register]
SHIL Rd Rs. | 				[Shifts Rs to the left by 1 and puts the resulting value to Rd]
SHIR Rd Rs.  |				[Shifts Rs to the right by 1 and puts the resulting value to Rd]
LOHI Rd immediate. |			[Puts a 6-bit value into the upper bits of a 12-bit value (due to a limitation with immediates)]

### Subroutines:
| Command | Description |
|:---:|:---:|
CALL destination. | 	[Saves the return address, then moves to destination]
RETN. | 			[Returns from a call stack address]

### Stack Control:
| Command | Description |
|:---:|:---:|
PUSH Rs. |	[Lowers the stack (SP - 1) / SP = SP - 1 then memory[SP] = Rs]
POPO Rd. | 	[Increases the stack (SP + 1) / Rd = memory[SP] then SP = SP + 1]

# Screenshots
## CPU (Logisim)
![CPU1](./Screenshots/CPU1.png)
> ^ The PC, SP, Step Register, RAM, and ROM.

![CPU2](./Screenshots/CPU2.png)
> ^ The Operations (OPCODE)

![CPU3](./Screenshots/CPU3.png)
> ^ R0-R3, RAM and ROM registers (divides the bits into instructions)

![CPU4](./Screenshots/CPU4.png)
>^ TTY, Keyboard, and 32x32 8-color Display (In the vCPU this is 64x64 btw)

## R Operating System
![ROS](./Screenshots/KERNEL.png)
>^ This is what the kernel looks like!

## R Programming Language
![Example](./Screenshots/BIOS.png)
>^ This is a program that prints something then waits 2 seconds before printing another, made entirely in the R programming language!