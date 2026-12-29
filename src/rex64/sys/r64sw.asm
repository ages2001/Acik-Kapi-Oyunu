; RetroExtender - REX64.SYS: the switch 32-bit Windows -> long mode -> 32-bit Windows
; by the Retro Driver Consortium (initial development: ages2001)
; Licensed under the GNU General Public License version 2.
;
; Flat binary (nasm -f bin), copied to page 0 of a block of 8 pages that every
; processor has for itself.  The block is mapped at three addresses:
;   K  where 32-bit Windows has it         (Windows' page tables and ours)
;   P  its physical address                (ours: needed while paging is off)
;   H  above 2^47, for the 64-bit code     (ours: in every program's tables)
; Nothing here is patched: every address is worked out from one of the bases.
; All of it runs with interrupts off.  An NMI finds a handler that is valid at
; each instruction: GDT, IDT and stack are always ones the current page tables
; (or the missing paging) can reach.

        bits 32
        org 0
base:
%define PAGE 1000h
IDT64   equ 1*PAGE
D       equ 2*PAGE              ; data
STK     equ 4*PAGE              ; end of page 3: stack for ring 0
IST1    equ 3*PAGE + 400h       ; stack of the NMI
STUBS   equ 4*PAGE
TL      equ 5*PAGE              ; page tables' root for the switch, long mode
T32     equ 6*PAGE              ; the same for 32-bit paging (PAE or not)
; data page: the program's state as in struct RUNCTX (r64sys.c)
gR      equ D+000h
gRIP    equ D+080h
gRFL    equ D+088h
gGSB    equ D+090h
gFSB    equ D+098h
gVEC    equ D+0A0h
gERR    equ D+0A4h
gCR2    equ D+0A8h
gFX     equ D+0C0h
hFX     equ D+2C0h
baK      equ D+500h
baP      equ D+508h
baH      equ D+510h
gCR3    equ D+518h
nmi     equ D+520h              ; an NMI came while Windows could not have it
hasSEP  equ D+524h
NXE     equ D+528h              ; 800h: pages that cannot run (EFER.NXE), 0: this processor has none
hESP    equ D+530h
hCR0    equ D+534h
hCR3    equ D+538h
hCR4    equ D+53Ch
hEFER   equ D+540h
nEFER   equ D+544h
hSEP    equ D+548h
hDR7    equ D+54Ch
hTR     equ D+550h
hLDT    equ D+552h
hDS     equ D+554h
hES     equ D+556h
hFS     equ D+558h
hGS     equ D+55Ah
hSS     equ D+55Ch
hGDT    equ D+560h              ; 6 bytes each, 8 apart
hIDT    equ D+568h
kGDT    equ D+570h              ; ours, by the three bases
kIDT    equ D+578h
pGDT    equ D+580h
pIDT    equ D+588h
hhGDT   equ D+590h              ; 10 bytes each, 16 apart
hhIDT   equ D+5A0h
TSS     equ D+600h
GDT     equ D+700h
IDTK    equ D+800h              ; 32-bit IDT for the way: NMI only
IDTP    equ D+840h

CSK32   equ 08h
CSK64   equ 10h
DSK     equ 18h
SELTSS  equ 40h
MEFER   equ 0C0000080h

        dd enter, nmi32k, nmi32p, nmi64p, isr, codeend       ; read by r64sys.c

; void __cdecl enter(void)
enter:  pop eax                 ; the near return becomes a far one: the way back ends with CS = 08h, and flat code has another selector under Windows 9x (28h)
        push cs
        push eax
        pushad
        pushfd
        call .a
.a:     pop ebx
        sub ebx, .a             ; ebx = K
        mov [ebx+hESP], esp
        sidt [ebx+hIDT]
        lidt [ebx+kIDT]         ; first of all: from here to the end an NMI is only remembered (selector 08h is flat code in Windows' GDT
                                ; as well).  Windows' own handler, or a driver's in front of it (WINSIMD sends NMIs from processor to
                                ; processor), would find half of its registers, or change a CR0 / CR4 that is put back below
        sgdt [ebx+hGDT]
        str [ebx+hTR]
        sldt [ebx+hLDT]
        mov [ebx+hDS], ds
        mov [ebx+hES], es
        mov [ebx+hFS], fs
        mov [ebx+hGS], gs
        mov [ebx+hSS], ss
        mov eax, dr7
        mov [ebx+hDR7], eax
        xor eax, eax
        mov dr7, eax
        mov eax, cr3
        mov [ebx+hCR3], eax
        mov eax, cr4
        mov [ebx+hCR4], eax
        or eax, 600h            ; OSFXSR, OSXMMEXCPT: FXSAVE takes the XMM registers too
        mov cr4, eax
        mov eax, cr0
        mov [ebx+hCR0], eax
        and eax, ~0Ch           ; EM, TS
        mov cr0, eax
        fxsave [ebx+hFX]        ; whoever owns the coprocessor's state: it comes back as it was
        cmp dword [ebx+hasSEP], 0
        je .b
        mov ecx, 174h           ; SYSENTER from 64-bit code would end in Windows' 32-bit entry: off
        rdmsr
        mov [ebx+hSEP], eax
        test eax, eax
        jz .b
        xor eax, eax
        xor edx, edx
        wrmsr
.b:     mov ecx, MEFER
        rdmsr
        mov [ebx+hEFER], eax
        and eax, ~1             ; no SYSCALL
        or eax, 100h            ; LME
        or eax, [ebx+NXE]
        mov [ebx+nEFER], eax
        lgdt [ebx+kGDT]
        lea esp, [ebx+STK]
        lea eax, [ebx+T32]      ; root of the 32-bit tables of the way (physical)
        mov edx, [ebx+baP]
        lea eax, [edx+T32]
        mov cr3, eax
        lea eax, [edx+.id]
        jmp eax
.id:    mov ebx, edx            ; ebx = P, where linear = physical
        lgdt [ebx+pGDT]
        lidt [ebx+pIDT]
        mov eax, DSK
        mov ss, eax
        mov ds, eax
        mov es, eax
        lea esp, [ebx+STK]
        mov eax, cr0
        and eax, 7FFFFFFFh
        mov cr0, eax            ; paging off
        jmp short .c
.c:     mov eax, [ebx+hCR4]
        and eax, 40h            ; MCE stays
        or eax, 620h            ; PAE, OSFXSR, OSXMMEXCPT; no PGE, no PSE
        mov cr4, eax
        lea eax, [ebx+TL]
        mov cr3, eax
        mov ecx, MEFER
        mov eax, [ebx+nEFER]
        xor edx, edx
        wrmsr
        mov eax, 80010033h      ; PG WP NE ET MP PE
        mov cr0, eax            ; long mode, still 32-bit code
        jmp short .d
.d:     push dword CSK64
        lea eax, [ebx+.l64]
        push eax
        retf
        bits 64
.l64:   mov ebx, ebx
        mov rbx, [rbx+baH]
        lea rax, [rbx+.hi]
        jmp rax
.hi:    lgdt [rbx+hhGDT]
        lidt [rbx+hhIDT]
        lea rsp, [rbx+STK]
        mov byte [rbx+GDT+SELTSS+5], 89h
        mov eax, SELTSS
        ltr ax
        xor eax, eax
        lldt ax
        mov eax, 2Bh
        mov ds, eax
        mov es, eax
        mov fs, eax
        mov gs, eax
        mov rax, [rbx+gCR3]     ; the program's own tables (they have H too)
        mov cr3, rax
        o64 fxrstor [rbx+gFX]
        mov ecx, 0C0000101h     ; GS base: the thread block
        mov eax, [rbx+gGSB]
        mov edx, [rbx+gGSB+4]
        wrmsr
        mov ecx, 0C0000100h
        mov eax, [rbx+gFSB]
        mov edx, [rbx+gFSB+4]
        wrmsr
        push 2Bh
        push qword [rbx+gR+4*8]
        push qword [rbx+gRFL]
        push 33h
        push qword [rbx+gRIP]
        mov rax, [rbx+gR+0*8]
        mov rcx, [rbx+gR+1*8]
        mov rdx, [rbx+gR+2*8]
        mov rbp, [rbx+gR+5*8]
        mov rsi, [rbx+gR+6*8]
        mov rdi, [rbx+gR+7*8]
        mov r8, [rbx+gR+8*8]
        mov r9, [rbx+gR+9*8]
        mov r10, [rbx+gR+10*8]
        mov r11, [rbx+gR+11*8]
        mov r12, [rbx+gR+12*8]
        mov r13, [rbx+gR+13*8]
        mov r14, [rbx+gR+14*8]
        mov r15, [rbx+gR+15*8]
        mov rbx, [rbx+gR+3*8]
        iretq

; every vector comes here: [rsp] vector, error code, then the processor's frame
isr: cmp byte [rsp], 2
        jne .n
        test byte [rsp+24], 3   ; an NMI in ring 0 is on its way in or out: remember it, go on
        jnz .n
        mov byte [rel base + nmi], 1
        add rsp, 16
        iretq
.n:     mov [rel base + gR+0*8], rax
        mov [rel base + gR+1*8], rcx
        mov [rel base + gR+2*8], rdx
        mov [rel base + gR+3*8], rbx
        mov [rel base + gR+5*8], rbp
        mov [rel base + gR+6*8], rsi
        mov [rel base + gR+7*8], rdi
        mov [rel base + gR+8*8], r8
        mov [rel base + gR+9*8], r9
        mov [rel base + gR+10*8], r10
        mov [rel base + gR+11*8], r11
        mov [rel base + gR+12*8], r12
        mov [rel base + gR+13*8], r13
        mov [rel base + gR+14*8], r14
        mov [rel base + gR+15*8], r15
        lea rbx, [rel base]
        pop rax
        pop rcx
        mov [rbx+gERR], ecx
        pop rcx
        mov [rbx+gRIP], rcx
        pop rcx
        test cl, 3
        jnz .u
        or eax, 100h            ; a fault of our own code (a return address the processor refuses)
.u:     mov [rbx+gVEC], eax
        pop rcx
        mov [rbx+gRFL], rcx
        pop rcx
        mov [rbx+gR+4*8], rcx
        cld
        mov rax, cr2
        mov [rbx+gCR2], rax
        o64 fxsave [rbx+gFX]
        mov edx, [rbx+baP]
        lea rax, [rdx+TL]
        mov cr3, rax
        lea rsp, [rbx+STK]
        push CSK32
        lea rax, [rdx+.c32]
        push rax
        retfq
        bits 32
.c32:   mov ebx, edx            ; ebx = P
        mov eax, DSK
        mov ss, eax
        mov ds, eax
        mov es, eax
        lea esp, [ebx+STK]
        lgdt [ebx+pGDT]
        lidt [ebx+pIDT]
        mov eax, cr0
        and eax, 7FFFFFFFh
        mov cr0, eax            ; paging off: out of long mode
        jmp short .e
.e:     mov ecx, MEFER
        mov eax, [ebx+hEFER]
        xor edx, edx
        wrmsr
        mov eax, [ebx+hCR4]
        or eax, 600h
        mov cr4, eax
        lea eax, [ebx+T32]
        mov cr3, eax
        mov eax, [ebx+hCR0]
        and eax, ~0Ch
        mov cr0, eax            ; 32-bit paging as Windows has it
        jmp short .f
.f:     mov ebx, [ebx+baK]
        lea eax, [ebx+.k]
        jmp eax
.k:     lgdt [ebx+kGDT]
        lidt [ebx+kIDT]
        lea esp, [ebx+STK]
        mov eax, [ebx+hCR3]
        mov cr3, eax
        lgdt [ebx+hGDT]
        mov ss, [ebx+hSS]
        mov esp, [ebx+hESP]
        mov eax, [ebx+hGDT+2]
        movzx ecx, word [ebx+hTR]
        and byte [eax+ecx+5], 0FDh      ; Windows' TSS: not busy, or LTR refuses it
        ltr cx
        lldt [ebx+hLDT]
        mov ds, [ebx+hDS]       ; (after the LDT: Windows 9x has selectors of it here)
        mov es, [ebx+hES]
        mov fs, [ebx+hFS]
        mov gs, [ebx+hGS]
        cmp dword [ebx+hasSEP], 0
        je .g
        mov eax, [ebx+hSEP]
        test eax, eax
        jz .g
        mov ecx, 174h
        xor edx, edx
        wrmsr
.g:     fxrstor [ebx+hFX]
        mov eax, [ebx+hCR4]
        mov cr4, eax
        mov eax, [ebx+hDR7]
        mov dr7, eax
        mov eax, [ebx+hCR0]
        mov cr0, eax
        lidt [ebx+hIDT]         ; last of all: every register is Windows' own again
        popfd
        popad
        retf

; an NMI on the way, 32-bit: remembered
nmi32k:
nmi32p: push eax
        call .x
.x:     pop eax
        sub eax, .x
        mov byte [ss:eax+nmi], 1
        pop eax
        iretd
        bits 64
nmi64p: mov byte [rel base + nmi], 1
        iretq
codeend:
        times PAGE-($-$$) db 0CCh
