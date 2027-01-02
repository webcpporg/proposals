# Paired x86-64 probes, clang

Compare the left direct wrapper and right generic wrapper by column. Rows reflect instruction order, with no attempt at alignment by control flow. The first 24 instructions are shown. Generate the full relocatable listing with the control's output directory outside the repository.

```text
direct_lift                                          | trait_lift
push r14                                             | push r14
push rbx                                             | push rbx
sub rsp,0x48                                         | sub rsp,0x88
mov rbx,rdx                                          | mov rbx,rdx
mov r14,rsi                                          | mov r14,rsi
mov rsi,rdi                                          | mov rsi,rdi
lea rdi,[rsp+0x18]                                   | mov rdx,QWORD PTR [rdi+0x48]
call 31a <direct_lift+0x1a>  _ZN7codegen6manualERKNS | mov rcx,QWORD PTR [rdi+0x50]
movzx eax,BYTE PTR [rsp+0x40]                        | lea r9,[rdi+0x58]
cmp al,0x1                                           | lea rax,[rdi+0x60]
jne 34f <direct_lift+0x4f>                           | mov rdi,QWORD PTR [rdi+0x40]
mov rcx,QWORD PTR [rsp+0x38]                         | mov QWORD PTR [rsp+0x20],rdi
mov QWORD PTR [r14+0x20],rcx                         | movups xmm0,XMMWORD PTR [rsi+0x20]
movups xmm0,XMMWORD PTR [rsp+0x18]                   | movups xmm1,XMMWORD PTR [rsi+0x30]
movups xmm1,XMMWORD PTR [rsp+0x28]                   | movups XMMWORD PTR [rsp+0x10],xmm1
movups XMMWORD PTR [r14+0x10],xmm1                   | movups XMMWORD PTR [rsp],xmm0
movups XMMWORD PTR [r14],xmm0                        | mov QWORD PTR [rsp+0x28],rax
xorps xmm0,xmm0                                      | lea rdi,[rsp+0x58]
movups XMMWORD PTR [rbx],xmm0                        | lea r8,[rsp+0x3f]
mov QWORD PTR [rbx+0x10],0x0                         | call 3f1 <trait_lift+0x51>  _ZN6webcpp9intrusive5tre
jmp 388 <direct_lift+0x88>                           | movzx eax,BYTE PTR [rsp+0x80]
cmp al,0x2                                           | cmp al,0x1
jne 368 <direct_lift+0x68>                           | jne 429 <trait_lift+0x89>
mov rcx,QWORD PTR [rsp+0x28]                         | mov rcx,QWORD PTR [rsp+0x78]
```

```text
direct_replace                                       | generic_replace
push r14                                             | push rbx
push rbx                                             | sub rsp,0x40
sub rsp,0xe8                                         | mov rbx,rcx
mov rbx,rdx                                          | mov r8,rdx
movdqu xmm0,XMMWORD PTR [rsi]                        | mov rdx,rsi
movdqu xmm1,XMMWORD PTR [rsi+0x10]                   | mov rsi,rdi
movdqu xmm2,XMMWORD PTR [rdi]                        | lea rcx,[rdx+0x20]
pcmpeqb xmm2,xmm0                                    | lea rdi,[rsp+0x20]
movdqu xmm0,XMMWORD PTR [rdi+0x10]                   | mov r9d,0x101
pcmpeqb xmm0,xmm1                                    | call 795 <generic_replace+0x25>  _ZN6webcpp9intrusiv
pand xmm0,xmm2                                       | movzx eax,BYTE PTR [rsp+0x38]
pmovmskb eax,xmm0                                    | cmp al,0x2
cmp eax,0xffff                                       | jne 7b3 <generic_replace+0x43>
je 516 <direct_replace+0x96>                         | mov rcx,QWORD PTR [rsp+0x30]
mov rax,QWORD PTR [rip+0x0] # 4bd <direct_replace+0x | mov QWORD PTR [rsp+0x10],rcx
shr rax,1                                            | movups xmm0,XMMWORD PTR [rsp+0x20]
movabs rcx,0x595588bd12bf6fe8                        | movaps XMMWORD PTR [rsp],xmm0
cmp rax,rcx                                          | jmp 7c3 <generic_replace+0x53>
je 4ee <direct_replace+0x6e>                         | xorps xmm0,xmm0
mov rax,QWORD PTR [rip+0x0] # 4d6 <direct_replace+0x | movaps XMMWORD PTR [rsp],xmm0
lea rdi,[rip+0x0] # 4dd <direct_replace+0x5d>  _ZN6w | mov QWORD PTR [rsp+0x10],0x0
mov esi,0x2                                          | mov rcx,QWORD PTR [rsp+0x10]
call QWORD PTR [rax+0x30]                            | mov QWORD PTR [rbx+0x10],rcx
mov ecx,0x2                                          | movaps xmm0,XMMWORD PTR [rsp]
```
