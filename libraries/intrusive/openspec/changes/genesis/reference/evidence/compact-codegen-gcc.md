# Paired x86-64 probes, gcc

Compare the left direct wrapper and right generic wrapper by column. Rows reflect instruction order, with no attempt at alignment by control flow. The first 24 instructions are shown. Generate the full relocatable listing with the control's output directory outside the repository.

```text
direct_lift                                          | trait_lift
push rbp                                             | push r15
mov rbp,rsi                                          | push r14
mov rsi,rdi                                          | push r13
push rbx                                             | push r12
mov rbx,rdx                                          | push rbp
sub rsp,0x58                                         | mov rbp,rdx
lea rax,[rsp+0x20]                                   | push rbx
mov rdi,rax                                          | sub rsp,0x178
call 20bc <direct_lift+0x1c>  _ZN7codegen6manualERKN | movdqu xmm0,XMMWORD PTR [rdi+0x20]
movzx eax,BYTE PTR [rsp+0x48]                        | mov rax,QWORD PTR [rdi+0x40]
cmp al,0x1                                           | mov rbx,QWORD PTR [rdi+0x48]
je 2110 <direct_lift+0x70>                           | mov r13,QWORD PTR [rdi+0x50]
cmp al,0x2                                           | movaps XMMWORD PTR [rsp+0x70],xmm0
je 20f0 <direct_lift+0x50>                           | movdqu xmm0,XMMWORD PTR [rdi+0x30]
xor eax,eax                                          | mov QWORD PTR [rsp+0x90],rax
xor edx,edx                                          | movaps XMMWORD PTR [rsp+0x80],xmm0
xor ecx,ecx                                          | cmp rbx,0x100
mov DWORD PTR [rsp],ecx                              | ja 157e <trait_lift+0x19e>
mov QWORD PTR [rsp+0x8],rdx                          | cmp rbx,r13
movdqa xmm0,XMMWORD PTR [rsp]                        | jb 157e <trait_lift+0x19e>
mov QWORD PTR [rbx+0x10],rax                         | mov r12,rsi
xor eax,eax                                          | cmp r13,rbx
movups XMMWORD PTR [rbx],xmm0                        | jae 16a2 <trait_lift+0x2c2>
add rsp,0x58                                         | imul rax,rbx,0xffffffffffffffd8
```

```text
direct_replace                                       | generic_replace
push r13                                             | push r15
push r12                                             | push r14
push rbp                                             | mov r14,rdx
mov rbp,rdx                                          | push r13
push rbx                                             | push r12
sub rsp,0xe8                                         | mov r12,rdi
mov rax,QWORD PTR [rsi+0x58]                         | push rbp
test rax,rax                                         | mov rbp,rcx
je 2200 <direct_replace+0xb0>                        | push rbx
movdqu xmm1,XMMWORD PTR [rax]                        | mov rbx,rsi
movdqu xmm0,XMMWORD PTR [rax+0x10]                   | sub rsp,0x228
mov r12,rdi                                          | mov r11,QWORD PTR [rdi+0x38]
mov rbx,rsi                                          | test r11b,0x1
mov rax,QWORD PTR [rax+0x20]                         | je bc <generic_replace+0x3c>
mov BYTE PTR [rsp+0x38],0x1                          | cmp r11,0x1
movaps XMMWORD PTR [rsp],xmm1                        | jne 2ae <generic_replace+0x22e>
mov rdx,QWORD PTR [rsp+0x8]                          | mov edx,DWORD PTR [rdi+0x28]
xor rdx,QWORD PTR [rsi+0x28]                         | test edx,edx
mov QWORD PTR [rsp+0x30],rax                         | jne 2ae <generic_replace+0x22e>
mov rax,QWORD PTR [rsp]                              | movzx esi,WORD PTR [r12+0x40]
xor rax,QWORD PTR [rsi+0x20]                         | mov r10d,DWORD PTR [rip+0x0] # c9 <generic_replace+0
movaps XMMWORD PTR [rsp+0x10],xmm1                   | lea rax,[r14+0x28]
or rax,rdx                                           | xor r11d,r11d
movaps XMMWORD PTR [rsp+0x20],xmm0                   | jmp 101 <generic_replace+0x81>
```
