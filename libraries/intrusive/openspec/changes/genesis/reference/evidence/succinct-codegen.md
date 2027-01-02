# Native bit navigation controls

Flags `-std=c++23 -O3 -DNDEBUG -mpopcnt -mbmi2 -fno-exceptions -fno-rtti -ffunction-sections -Wall -Wextra -Werror`

The client checks both paths before inspection. The rank and select probes
use a complete 64-bit word. Parent navigation requires a nonroot node
of a valid unary degree sequence stored in 63 bits. Counts are static
instructions in each entry point, including cold branches. Compare any
calls and jumps in context. Counts describe code size and flow.

## g++ (Debian 14.2.0-19) 14.2.0

Control translation unit compiled in 9.381 s once.
Linked check executable 18664 bytes.

Selected object sections in bytes, including any startup entries.

```text
.text._ZNK5boost6system14error_category6failedEi                                      6      0
.rodata._ZNK5boost6system6detail22generic_error_category4nameEv.str1.1                8      0
.text._ZNK5boost6system6detail22generic_error_category4nameEv                         8      0
.rodata._ZNK5boost6system6detail21system_error_category4nameEv.str1.1                 7      0
.text._ZNK5boost6system6detail21system_error_category4nameEv                          8      0
.text._ZNK5boost6system6detail21system_error_category23default_error_conditionEi     29      0
.rodata._ZNK5boost6system6detail22interop_error_category4nameEv.str1.1               12      0
.text._ZNK5boost6system6detail22interop_error_category4nameEv                         8      0
.text._ZNK5boost6system14error_category23default_error_conditionEi                    8      0
.rodata._ZNK5boost6system6detail22interop_error_category7messageEiPcm.str1.1         25      0
.text._ZNK5boost6system6detail22interop_error_category7messageEiPcm                  33      0
.rodata._ZNK5boost6system14error_category7messageEiPcm.str1.1                         3      0
.text._ZNK5boost6system14error_category7messageEiPcm                                117      0
.text._ZNK5boost6system14error_category10equivalentERKNS0_10error_codeEi            176      0
.text._ZNK5boost6system14error_category10equivalentEiRKNS0_15error_conditionE       135      0
.text._ZNK5boost6system6detail22generic_error_category7messageEiPcm                  74      0
.text._ZNK5boost6system6detail21system_error_category7messageEiPcm                   74      0
.rodata._ZNK5boost6system6detail22generic_error_category7messageB5cxx11Ei.str1.8     50      0
.text._ZNK5boost6system6detail22generic_error_category7messageB5cxx11Ei             170      0
.text._ZNK5boost6system6detail21system_error_category7messageB5cxx11Ei              170      0
.text._ZNK5boost6system6detail22interop_error_category7messageB5cxx11Ei             233      0
.text.direct_rank                                                                    34      0
.text.view_rank                                                                      39      0
.text.direct_select                                                                  67      0
.text.view_select                                                                    67      0
.text.direct_parent                                                                  91      0
.text.view_parent                                                                    91      0
.text.static_lookup                                                                 745      0
.rodata                                                                             120      0
```

Static counts include padding instructions. Branches include jumps.
Loads and stores count mov-family instructions with a memory operand.
Stack counts immediate subtractions from RSP. Pushes are separate.
These local counts exclude callees and cannot measure runtime traffic.

| Entry | Instructions | Calls | Indirect | Jumps | Loads | Stores | Stack B | Pushes |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `direct_rank` | 10 | 0 | 0 | 2 | 0 | 0 | 0 | 0 |
| `view_rank` | 12 | 0 | 0 | 3 | 0 | 0 | 0 | 0 |
| `direct_select` | 19 | 0 | 0 | 3 | 0 | 0 | 0 | 0 |
| `view_select` | 21 | 0 | 0 | 3 | 0 | 0 | 0 | 0 |
| `direct_parent` | 24 | 0 | 0 | 3 | 0 | 0 | 0 | 0 |
| `view_parent` | 27 | 0 | 0 | 3 | 0 | 0 | 0 | 0 |
| `static_lookup` | 171 | 0 | 0 | 52 | 4 | 0 | 0 | 2 |

### rank

Direct 10 instructions. View 12 instructions.

```text
Direct                                           View
mov    rax,0xffffffffffffffff                    mov    rax,0xffffffffffffffff
cmp    rsi,0x40                                  cmp    rsi,0x40
ja     21                                        ja     26
je     1a                                        xor    eax,eax
shlx   rax,rax,rsi                               test   rsi,rsi
not    rax                                       je     26
and    rdi,rax                                   cmp    rsi,0x40
xor    eax,eax                                   je     1f
popcnt rax,rdi                                   bzhi   rdi,rdi,rsi
ret                                              xor    eax,eax
                                                 popcnt rax,rdi
                                                 ret
```

### select

Direct 19 instructions. View 21 instructions.

```text
Direct                                           View
xor    edx,edx                                   xor    edx,edx
mov    rax,0xffffffffffffffff                    mov    rax,0xffffffffffffffff
popcnt rdx,rdi                                   popcnt rdx,rdi
cmp    rsi,rdx                                   cmp    rsi,rdx
jae    42                                        jb     18
test   rsi,rsi                                   ret
je     2d                                        nop    DWORD PTR [rax+0x0]
nop    DWORD PTR [rax+rax*1+0x0]                 test   rsi,rsi
lea    rax,[rdi-0x1]                             je     2d
and    rdi,rax                                   nop    DWORD PTR [rax]
sub    rsi,0x1                                   lea    rax,[rdi-0x1]
jne    20                                        and    rdi,rax
xor    eax,eax                                   sub    rsi,0x1
mov    edx,0x40                                  jne    20
tzcnt  rax,rdi                                   xor    eax,eax
test   rdi,rdi                                   mov    edx,0x40
cdqe                                             tzcnt  rax,rdi
cmove  rax,rdx                                   test   rdi,rdi
ret                                              cdqe
                                                 cmove  rax,rdx
                                                 ret
```

### parent

Direct 24 instructions. View 27 instructions.

```text
Direct                                           View
btr    rdi,0x3f                                  btr    rdi,0x3f
xor    ecx,ecx                                   xor    ecx,ecx
lea    rax,[rsi-0x1]                             lea    rax,[rsi-0x1]
mov    rdx,0xffffffffffffffff                    mov    rdx,0xffffffffffffffff
popcnt rcx,rdi                                   popcnt rcx,rdi
cmp    rax,rcx                                   cmp    rax,rcx
jae    53                                        jb     28
test   rax,rax                                   sub    rdx,rsi
je     3d                                        lea    rax,[rdx+0x1]
data16 cs nop WORD PTR [rax+rax*1+0x0]           ret
nop    DWORD PTR [rax+0x0]                       nop    DWORD PTR [rax+0x0]
lea    rdx,[rdi-0x1]                             test   rax,rax
and    rdi,rdx                                   je     3d
sub    rax,0x1                                   nop    DWORD PTR [rax]
jne    30                                        lea    rdx,[rdi-0x1]
xor    edx,edx                                   and    rdi,rdx
mov    eax,0x40                                  sub    rax,0x1
tzcnt  rdx,rdi                                   jne    30
test   rdi,rdi                                   xor    edx,edx
movsxd rdx,edx                                   mov    eax,0x40
cmove  rdx,rax                                   tzcnt  rdx,rdi
sub    rdx,rsi                                   test   rdi,rdi
lea    rax,[rdx+0x1]                             movsxd rdx,edx
ret                                              cmove  rdx,rax
                                                 sub    rdx,rsi
                                                 lea    rax,[rdx+0x1]
                                                 ret
```

## clang version 24.0.0git (https:/github.com/llvm/llvm-project f718ebe873411a562ef6e5c27da36d75b7aaec98)

Control translation unit compiled in 3.557 s once.
Linked check executable 21112 bytes.

Selected object sections in bytes, including any startup entries.

```text
.text.direct_rank                                                                                                 35      0
.text.view_rank                                                                                                   63      0
.text.direct_select                                                                                              156      0
.text.view_select                                                                                                 75      0
.text.direct_parent                                                                                              167      0
.text.view_parent                                                                                                 86      0
.text.static_lookup                                                                                              362      0
.text._ZNK6webcpp9intrusive24basic_succinct_trie_viewImE4findESt17basic_string_viewIcSt11char_traitsIcEE        1014      0
.text._ZNK6webcpp9intrusive15bit_vector_view6selectEmb                                                           609      0
.text._ZNK6webcpp9intrusive24basic_succinct_trie_viewImE7matchesEmSt17basic_string_viewIcSt11char_traitsIcEEb    413      0
.rodata                                                                                                          120      0
.rodata.str1.1                                                                                                    75      0
```

Static counts include padding instructions. Branches include jumps.
Loads and stores count mov-family instructions with a memory operand.
Stack counts immediate subtractions from RSP. Pushes are separate.
These local counts exclude callees and cannot measure runtime traffic.

| Entry | Instructions | Calls | Indirect | Jumps | Loads | Stores | Stack B | Pushes |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `direct_rank` | 9 | 0 | 0 | 1 | 0 | 0 | 0 | 0 |
| `view_rank` | 16 | 0 | 0 | 2 | 0 | 0 | 0 | 0 |
| `direct_select` | 48 | 0 | 0 | 8 | 0 | 0 | 0 | 0 |
| `view_select` | 15 | 1 | 0 | 0 | 0 | 7 | 88 | 0 |
| `direct_parent` | 51 | 0 | 0 | 8 | 0 | 0 | 0 | 0 |
| `view_parent` | 21 | 1 | 0 | 0 | 0 | 7 | 80 | 1 |
| `static_lookup` | 51 | 1 | 0 | 1 | 1 | 31 | 296 | 0 |

Local calls with relocation targets

```text
view_select  41:	call   46 <view_select+0x46>	42: R_X86_64_PLT32	_ZNK6webcpp9intrusive15bit_vector_view6selectEmb-0x4
view_parent  48:	call   4d <view_parent+0x4d>	49: R_X86_64_PLT32	_ZNK6webcpp9intrusive15bit_vector_view6selectEmb-0x4
static_lookup  146:	call   14b <static_lookup+0x14b>	147: R_X86_64_PLT32	_ZNK6webcpp9intrusive24basic_succinct_trie_viewImE4findESt17basic_string_viewIcSt11char_traitsIcEE-0x4
```

### rank

Direct 9 instructions. View 16 instructions.

```text
Direct                                           View
mov    rax,0xffffffffffffffff                    mov    rax,0xffffffffffffffff
cmp    rsi,0x40                                  cmp    rsi,0x40
ja     22                                        ja     3b
bzhi   rcx,rax,rsi                               test   rsi,rsi
cmp    rsi,0x40                                  je     3c
cmove  rcx,rax                                   cmp    rsi,0x40
and    rcx,rdi                                   movabs rax,0x7fffffffffffffff
popcnt rax,rcx                                   shlx   rax,rax,rsi
ret                                              not    rax
                                                 mov    rcx,0xffffffffffffffff
                                                 cmovne rcx,rax
                                                 and    rdi,rcx
                                                 popcnt rax,rdi
                                                 ret
                                                 xor    eax,eax
                                                 ret
```

### select

Direct 48 instructions. View 15 instructions.

```text
Direct                                           View
popcnt rax,rdi                                   sub    rsp,0x58
cmp    rsi,rax                                   mov    QWORD PTR [rsp+0x8],rdi
jae    89                                        lea    rax,[rsp+0x8]
test   rsi,rsi                                   mov    QWORD PTR [rsp+0x10],rax
je     7e                                        mov    QWORD PTR [rsp+0x18],0x1
mov    rax,rsi                                   mov    QWORD PTR [rsp+0x20],0x40
and    rax,0x7                                   xorps  xmm0,xmm0
je     91                                        movups XMMWORD PTR [rsp+0x28],xmm0
xor    ecx,ecx                                   movups XMMWORD PTR [rsp+0x38],xmm0
nop    WORD PTR [rax+rax*1+0x0]                  movups XMMWORD PTR [rsp+0x48],xmm0
mov    rdx,rdi                                   lea    rdi,[rsp+0x10]
dec    rdi                                       mov    edx,0x1
and    rdi,rdx                                   call   46
inc    rcx                                       add    rsp,0x58
cmp    rax,rcx                                   ret
jne    20
mov    rax,rsi
sub    rax,rcx
cmp    rsi,0x8
jb     7e
nop    DWORD PTR [rax]
lea    rcx,[rdi-0x1]
and    rcx,rdi
lea    rdx,[rcx-0x2]
and    rdx,rcx
lea    rcx,[rdx-0x2]
and    rcx,rdx
lea    rdx,[rcx-0x2]
and    rdx,rcx
lea    rcx,[rdx-0x2]
and    rcx,rdx
lea    rdx,[rcx-0x1]
and    rdx,rcx
lea    rcx,[rdx-0x2]
and    rcx,rdx
lea    rdi,[rcx-0x2]
and    rdi,rcx
add    rax,0xfffffffffffffff8
jne    40
mov    eax,0x40
tzcnt  rax,rdi
ret
mov    rax,0xffffffffffffffff
ret
mov    rax,rsi
cmp    rsi,0x8
jae    40
jmp    7e
```

### parent

Direct 51 instructions. View 21 instructions.

```text
Direct                                           View
mov    al,0x3f                                   push   rbx
bzhi   rdx,rdi,rax                               sub    rsp,0x50
lea    rcx,[rsi-0x1]                             mov    rbx,rsi
popcnt rdi,rdx                                   mov    QWORD PTR [rsp],rdi
mov    rax,0xffffffffffffffff                    mov    rax,rsp
cmp    rcx,rdi                                   mov    QWORD PTR [rsp+0x8],rax
jae    98                                        mov    QWORD PTR [rsp+0x10],0x1
test   rcx,rcx                                   mov    QWORD PTR [rsp+0x18],0x3f
je     8e                                        xorps  xmm0,xmm0
add    rsi,0xfffffffffffffffe                    movups XMMWORD PTR [rsp+0x20],xmm0
mov    rax,rcx                                   movups XMMWORD PTR [rsp+0x30],xmm0
and    rax,0x7                                   movups XMMWORD PTR [rsp+0x40],xmm0
je     9c                                        dec    rbx
xor    edi,edi                                   lea    rdi,[rsp+0x8]
mov    r8,rdx                                    mov    rsi,rbx
dec    rdx                                       mov    edx,0x1
and    rdx,r8                                    call   4d
inc    rdi                                       sub    rax,rbx
cmp    rax,rdi                                   add    rsp,0x50
jne    30                                        pop    rbx
mov    rax,rcx                                   ret
sub    rax,rdi
cmp    rsi,0x7
jb     8e
nop    DWORD PTR [rax]
lea    rsi,[rdx-0x1]
and    rsi,rdx
lea    rdx,[rsi-0x2]
and    rdx,rsi
lea    rsi,[rdx-0x2]
and    rsi,rdx
lea    rdx,[rsi-0x2]
and    rdx,rsi
lea    rsi,[rdx-0x2]
and    rsi,rdx
lea    rdx,[rsi-0x1]
and    rdx,rsi
lea    rsi,[rdx-0x2]
and    rsi,rdx
lea    rdx,[rsi-0x2]
and    rdx,rsi
add    rax,0xfffffffffffffff8
jne    50
mov    eax,0x40
tzcnt  rax,rdx
sub    rax,rcx
ret
mov    rax,rcx
cmp    rsi,0x7
jae    50
jmp    8e
```
