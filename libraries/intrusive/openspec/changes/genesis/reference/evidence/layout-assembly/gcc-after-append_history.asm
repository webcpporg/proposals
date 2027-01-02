0000000000000000 <append_history>:
   0:	48 b8 fe ff ff ff ff ff ff 7f 	movabs rax,0x7ffffffffffffffe
   a:	41 57                	push   r15
   c:	41 56                	push   r14
   e:	41 55                	push   r13
  10:	41 54                	push   r12
  12:	55                   	push   rbp
  13:	53                   	push   rbx
  14:	48 83 ec 28          	sub    rsp,0x28
  18:	48 8b 6f 18          	mov    rbp,QWORD PTR [rdi+0x18]
  1c:	48 89 7c 24 10       	mov    QWORD PTR [rsp+0x10],rdi
  21:	48 39 e8             	cmp    rax,rbp
  24:	73 1a                	jae    40 <append_history+0x40>
  26:	48 83 c4 28          	add    rsp,0x28
  2a:	31 c0                	xor    eax,eax
  2c:	5b                   	pop    rbx
  2d:	5d                   	pop    rbp
  2e:	41 5c                	pop    r12
  30:	41 5d                	pop    r13
  32:	41 5e                	pop    r14
  34:	41 5f                	pop    r15
  36:	c3                   	ret
  37:	66 0f 1f 84 00 00 00 00 00 	nop    WORD PTR [rax+rax*1+0x0]
  40:	48 89 f9             	mov    rcx,rdi
  43:	48 89 e8             	mov    rax,rbp
  46:	48 8b 7f 10          	mov    rdi,QWORD PTR [rdi+0x10]
  4a:	48 8b 51 08          	mov    rdx,QWORD PTR [rcx+0x8]
  4e:	48 f7 d0             	not    rax
  51:	f3 48 0f bc c0       	tzcnt  rax,rax
  56:	48 89 7c 24 18       	mov    QWORD PTR [rsp+0x18],rdi
  5b:	48 89 14 24          	mov    QWORD PTR [rsp],rdx
  5f:	48 63 d8             	movsxd rbx,eax
  62:	48 29 fa             	sub    rdx,rdi
  65:	48 89 5c 24 08       	mov    QWORD PTR [rsp+0x8],rbx
  6a:	48 39 d3             	cmp    rbx,rdx
  6d:	73 b7                	jae    26 <append_history+0x26>
  6f:	48 8b 11             	mov    rdx,QWORD PTR [rcx]
  72:	4c 8d 34 fa          	lea    r14,[rdx+rdi*8]
  76:	48 89 14 24          	mov    QWORD PTR [rsp],rdx
  7a:	41 89 36             	mov    DWORD PTR [r14],esi
  7d:	41 c6 46 04 01       	mov    BYTE PTR [r14+0x4],0x1
  82:	85 c0                	test   eax,eax
  84:	0f 84 f7 00 00 00    	je     181 <append_history+0x181>
  8a:	4d 8d 6e 08          	lea    r13,[r14+0x8]
  8e:	45 31 ff             	xor    r15d,r15d
  91:	4d 89 ec             	mov    r12,r13
  94:	66 66 2e 0f 1f 84 00 00 00 00 00 	data16 cs nop WORD PTR [rax+rax*1+0x0]
  9f:	90                   	nop
  a0:	44 89 f9             	mov    ecx,r15d
  a3:	48 89 eb             	mov    rbx,rbp
  a6:	48 d3 eb             	shr    rbx,cl
  a9:	48 d3 e3             	shl    rbx,cl
  ac:	48 83 eb 01          	sub    rbx,0x1
  b0:	48 89 df             	mov    rdi,rbx
  b3:	e8 00 00 00 00       	call   b8 <append_history+0xb8>	b4: R_X86_64_PLT32	__popcountdi2-0x4
  b8:	4c 89 ff             	mov    rdi,r15
  bb:	48 8b 14 24          	mov    rdx,QWORD PTR [rsp]
  bf:	48 98                	cdqe
  c1:	48 29 c7             	sub    rdi,rax
  c4:	48 8d 04 5f          	lea    rax,[rdi+rbx*2]
  c8:	48 8d 04 c2          	lea    rax,[rdx+rax*8]
  cc:	80 78 04 00          	cmp    BYTE PTR [rax+0x4],0x0
  d0:	74 08                	je     da <append_history+0xda>
  d2:	41 80 7c 24 fc 00    	cmp    BYTE PTR [r12-0x4],0x0
  d8:	75 46                	jne    120 <append_history+0x120>
  da:	4d 39 f4             	cmp    r12,r14
  dd:	75 25                	jne    104 <append_history+0x104>
  df:	e9 42 ff ff ff       	jmp    26 <append_history+0x26>
  e4:	66 66 2e 0f 1f 84 00 00 00 00 00 	data16 cs nop WORD PTR [rax+rax*1+0x0]
  ef:	66 66 2e 0f 1f 84 00 00 00 00 00 	data16 cs nop WORD PTR [rax+rax*1+0x0]
  fa:	66 0f 1f 44 00 00    	nop    WORD PTR [rax+rax*1+0x0]
 100:	49 83 c5 08          	add    r13,0x8
 104:	41 c6 46 04 00       	mov    BYTE PTR [r14+0x4],0x0
 109:	4d 89 ee             	mov    r14,r13
 10c:	4d 39 e5             	cmp    r13,r12
 10f:	75 ef                	jne    100 <append_history+0x100>
 111:	e9 10 ff ff ff       	jmp    26 <append_history+0x26>
 116:	66 2e 0f 1f 84 00 00 00 00 00 	cs nop WORD PTR [rax+rax*1+0x0]
 120:	8b 00                	mov    eax,DWORD PTR [rax]
 122:	41 03 44 24 f8       	add    eax,DWORD PTR [r12-0x8]
 127:	41 c6 44 24 04 01    	mov    BYTE PTR [r12+0x4],0x1
 12d:	49 83 c4 08          	add    r12,0x8
 131:	41 89 44 24 f8       	mov    DWORD PTR [r12-0x8],eax
 136:	49 8d 47 01          	lea    rax,[r15+0x1]
 13a:	48 39 44 24 08       	cmp    QWORD PTR [rsp+0x8],rax
 13f:	74 0f                	je     150 <append_history+0x150>
 141:	49 89 c7             	mov    r15,rax
 144:	e9 57 ff ff ff       	jmp    a0 <append_history+0xa0>
 149:	0f 1f 80 00 00 00 00 	nop    DWORD PTR [rax+0x0]
 150:	49 8d 4f 02          	lea    rcx,[r15+0x2]
 154:	4c 8b 7c 24 18       	mov    r15,QWORD PTR [rsp+0x18]
 159:	48 8b 44 24 10       	mov    rax,QWORD PTR [rsp+0x10]
 15e:	48 83 c5 01          	add    rbp,0x1
 162:	49 01 cf             	add    r15,rcx
 165:	48 89 68 18          	mov    QWORD PTR [rax+0x18],rbp
 169:	4c 89 78 10          	mov    QWORD PTR [rax+0x10],r15
 16d:	48 83 c4 28          	add    rsp,0x28
 171:	b8 01 00 00 00       	mov    eax,0x1
 176:	5b                   	pop    rbx
 177:	5d                   	pop    rbp
 178:	41 5c                	pop    r12
 17a:	41 5d                	pop    r13
 17c:	41 5e                	pop    r14
 17e:	41 5f                	pop    r15
 180:	c3                   	ret
 181:	b9 01 00 00 00       	mov    ecx,0x1
 186:	eb cc                	jmp    154 <append_history+0x154>
