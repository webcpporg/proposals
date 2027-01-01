0000000000000000 <append_history>:
   0:	48 b8 fe ff ff ff ff ff ff 7f 	movabs rax,0x7ffffffffffffffe
   a:	41 57                	push   r15
   c:	41 56                	push   r14
   e:	41 55                	push   r13
  10:	41 54                	push   r12
  12:	55                   	push   rbp
  13:	53                   	push   rbx
  14:	48 83 ec 28          	sub    rsp,0x28
  18:	4c 8b 67 18          	mov    r12,QWORD PTR [rdi+0x18]
  1c:	48 89 7c 24 10       	mov    QWORD PTR [rsp+0x10],rdi
  21:	4c 39 e0             	cmp    rax,r12
  24:	0f 82 c7 00 00 00    	jb     f1 <append_history+0xf1>
  2a:	48 89 f9             	mov    rcx,rdi
  2d:	4c 89 e0             	mov    rax,r12
  30:	48 8b 7f 10          	mov    rdi,QWORD PTR [rdi+0x10]
  34:	48 8b 51 08          	mov    rdx,QWORD PTR [rcx+0x8]
  38:	48 f7 d0             	not    rax
  3b:	f3 48 0f bc c0       	tzcnt  rax,rax
  40:	48 89 7c 24 18       	mov    QWORD PTR [rsp+0x18],rdi
  45:	48 89 54 24 08       	mov    QWORD PTR [rsp+0x8],rdx
  4a:	48 63 d8             	movsxd rbx,eax
  4d:	48 29 fa             	sub    rdx,rdi
  50:	48 89 1c 24          	mov    QWORD PTR [rsp],rbx
  54:	48 39 d3             	cmp    rbx,rdx
  57:	0f 83 94 00 00 00    	jae    f1 <append_history+0xf1>
  5d:	48 8b 11             	mov    rdx,QWORD PTR [rcx]
  60:	4c 8d 34 fa          	lea    r14,[rdx+rdi*8]
  64:	48 89 54 24 08       	mov    QWORD PTR [rsp+0x8],rdx
  69:	41 89 36             	mov    DWORD PTR [r14],esi
  6c:	41 c6 46 04 01       	mov    BYTE PTR [r14+0x4],0x1
  71:	85 c0                	test   eax,eax
  73:	0f 84 e8 00 00 00    	je     161 <append_history+0x161>
  79:	49 8d 6e 08          	lea    rbp,[r14+0x8]
  7d:	45 31 ff             	xor    r15d,r15d
  80:	49 89 ed             	mov    r13,rbp
  83:	66 66 2e 0f 1f 84 00 00 00 00 00 	data16 cs nop WORD PTR [rax+rax*1+0x0]
  8e:	66 90                	xchg   ax,ax
  90:	44 89 f9             	mov    ecx,r15d
  93:	4c 89 e3             	mov    rbx,r12
  96:	48 d3 eb             	shr    rbx,cl
  99:	48 d3 e3             	shl    rbx,cl
  9c:	48 83 eb 01          	sub    rbx,0x1
  a0:	48 89 df             	mov    rdi,rbx
  a3:	e8 00 00 00 00       	call   a8 <append_history+0xa8>	a4: R_X86_64_PLT32	__popcountdi2-0x4
  a8:	4c 89 ff             	mov    rdi,r15
  ab:	48 8b 54 24 08       	mov    rdx,QWORD PTR [rsp+0x8]
  b0:	48 98                	cdqe
  b2:	48 29 c7             	sub    rdi,rax
  b5:	48 8d 04 5f          	lea    rax,[rdi+rbx*2]
  b9:	48 8d 04 c2          	lea    rax,[rdx+rax*8]
  bd:	80 78 04 00          	cmp    BYTE PTR [rax+0x4],0x0
  c1:	74 07                	je     ca <append_history+0xca>
  c3:	41 80 7d fc 00       	cmp    BYTE PTR [r13-0x4],0x0
  c8:	75 3e                	jne    108 <append_history+0x108>
  ca:	4d 39 ee             	cmp    r14,r13
  cd:	75 15                	jne    e4 <append_history+0xe4>
  cf:	eb 20                	jmp    f1 <append_history+0xf1>
  d1:	66 66 2e 0f 1f 84 00 00 00 00 00 	data16 cs nop WORD PTR [rax+rax*1+0x0]
  dc:	0f 1f 40 00          	nop    DWORD PTR [rax+0x0]
  e0:	48 83 c5 08          	add    rbp,0x8
  e4:	41 c6 46 04 00       	mov    BYTE PTR [r14+0x4],0x0
  e9:	49 89 ee             	mov    r14,rbp
  ec:	49 39 ed             	cmp    r13,rbp
  ef:	75 ef                	jne    e0 <append_history+0xe0>
  f1:	48 83 c4 28          	add    rsp,0x28
  f5:	31 c0                	xor    eax,eax
  f7:	5b                   	pop    rbx
  f8:	5d                   	pop    rbp
  f9:	41 5c                	pop    r12
  fb:	41 5d                	pop    r13
  fd:	41 5e                	pop    r14
  ff:	41 5f                	pop    r15
 101:	c3                   	ret
 102:	66 0f 1f 44 00 00    	nop    WORD PTR [rax+rax*1+0x0]
 108:	8b 00                	mov    eax,DWORD PTR [rax]
 10a:	41 03 45 f8          	add    eax,DWORD PTR [r13-0x8]
 10e:	41 c6 45 04 01       	mov    BYTE PTR [r13+0x4],0x1
 113:	49 83 c5 08          	add    r13,0x8
 117:	41 89 45 f8          	mov    DWORD PTR [r13-0x8],eax
 11b:	49 8d 47 01          	lea    rax,[r15+0x1]
 11f:	48 39 04 24          	cmp    QWORD PTR [rsp],rax
 123:	74 0b                	je     130 <append_history+0x130>
 125:	49 89 c7             	mov    r15,rax
 128:	e9 63 ff ff ff       	jmp    90 <append_history+0x90>
 12d:	0f 1f 00             	nop    DWORD PTR [rax]
 130:	49 8d 4f 02          	lea    rcx,[r15+0x2]
 134:	4c 8b 7c 24 18       	mov    r15,QWORD PTR [rsp+0x18]
 139:	48 8b 44 24 10       	mov    rax,QWORD PTR [rsp+0x10]
 13e:	49 83 c4 01          	add    r12,0x1
 142:	49 01 cf             	add    r15,rcx
 145:	4c 89 60 18          	mov    QWORD PTR [rax+0x18],r12
 149:	4c 89 78 10          	mov    QWORD PTR [rax+0x10],r15
 14d:	48 83 c4 28          	add    rsp,0x28
 151:	b8 01 00 00 00       	mov    eax,0x1
 156:	5b                   	pop    rbx
 157:	5d                   	pop    rbp
 158:	41 5c                	pop    r12
 15a:	41 5d                	pop    r13
 15c:	41 5e                	pop    r14
 15e:	41 5f                	pop    r15
 160:	c3                   	ret
 161:	b9 01 00 00 00       	mov    ecx,0x1
 166:	eb cc                	jmp    134 <append_history+0x134>
