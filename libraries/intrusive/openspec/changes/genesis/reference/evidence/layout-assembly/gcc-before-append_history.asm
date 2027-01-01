0000000000000000 <append_history>:
   0:	48 b8 ff ff ff ff ff ff ff 7f 	movabs rax,0x7fffffffffffffff
   a:	41 57                	push   r15
   c:	41 56                	push   r14
   e:	41 55                	push   r13
  10:	41 54                	push   r12
  12:	55                   	push   rbp
  13:	53                   	push   rbx
  14:	48 83 ec 28          	sub    rsp,0x28
  18:	48 8b 6f 18          	mov    rbp,QWORD PTR [rdi+0x18]
  1c:	48 89 7c 24 10       	mov    QWORD PTR [rsp+0x10],rdi
  21:	48 39 c5             	cmp    rbp,rax
  24:	0f 84 07 01 00 00    	je     131 <append_history+0x131>
  2a:	49 89 ec             	mov    r12,rbp
  2d:	49 83 f4 ff          	xor    r12,0xffffffffffffffff
  31:	0f 84 11 01 00 00    	je     148 <append_history+0x148>
  37:	48 89 f9             	mov    rcx,rdi
  3a:	48 8b 7f 10          	mov    rdi,QWORD PTR [rdi+0x10]
  3e:	f3 4d 0f bc e4       	tzcnt  r12,r12
  43:	48 8b 41 08          	mov    rax,QWORD PTR [rcx+0x8]
  47:	49 63 d4             	movsxd rdx,r12d
  4a:	48 89 7c 24 18       	mov    QWORD PTR [rsp+0x18],rdi
  4f:	48 89 04 24          	mov    QWORD PTR [rsp],rax
  53:	48 c1 e0 03          	shl    rax,0x3
  57:	48 c1 f8 03          	sar    rax,0x3
  5b:	48 29 f8             	sub    rax,rdi
  5e:	48 39 c2             	cmp    rdx,rax
  61:	0f 83 ca 00 00 00    	jae    131 <append_history+0x131>
  67:	48 8b 01             	mov    rax,QWORD PTR [rcx]
  6a:	4c 8d 3c f8          	lea    r15,[rax+rdi*8]
  6e:	48 89 04 24          	mov    QWORD PTR [rsp],rax
  72:	41 89 37             	mov    DWORD PTR [r15],esi
  75:	41 c6 47 04 01       	mov    BYTE PTR [r15+0x4],0x1
  7a:	45 85 e4             	test   r12d,r12d
  7d:	0f 84 42 01 00 00    	je     1c5 <append_history+0x1c5>
  83:	44 89 e0             	mov    eax,r12d
  86:	4d 8d 6f 08          	lea    r13,[r15+0x8]
  8a:	45 31 e4             	xor    r12d,r12d
  8d:	48 89 44 24 08       	mov    QWORD PTR [rsp+0x8],rax
  92:	4d 89 ee             	mov    r14,r13
  95:	eb 36                	jmp    cd <append_history+0xcd>
  97:	66 0f 1f 84 00 00 00 00 00 	nop    WORD PTR [rax+rax*1+0x0]
  a0:	41 80 7e fc 00       	cmp    BYTE PTR [r14-0x4],0x0
  a5:	74 58                	je     ff <append_history+0xff>
  a7:	8b 00                	mov    eax,DWORD PTR [rax]
  a9:	41 03 46 f8          	add    eax,DWORD PTR [r14-0x8]
  ad:	41 c6 46 04 01       	mov    BYTE PTR [r14+0x4],0x1
  b2:	49 83 c6 08          	add    r14,0x8
  b6:	41 89 46 f8          	mov    DWORD PTR [r14-0x8],eax
  ba:	49 8d 44 24 01       	lea    rax,[r12+0x1]
  bf:	48 39 44 24 08       	cmp    QWORD PTR [rsp+0x8],rax
  c4:	0f 84 c6 00 00 00    	je     190 <append_history+0x190>
  ca:	49 89 c4             	mov    r12,rax
  cd:	44 89 e1             	mov    ecx,r12d
  d0:	48 89 eb             	mov    rbx,rbp
  d3:	48 d3 eb             	shr    rbx,cl
  d6:	48 d3 e3             	shl    rbx,cl
  d9:	48 83 eb 01          	sub    rbx,0x1
  dd:	48 89 df             	mov    rdi,rbx
  e0:	e8 00 00 00 00       	call   e5 <append_history+0xe5>	e1: R_X86_64_PLT32	__popcountdi2-0x4
  e5:	4c 89 e7             	mov    rdi,r12
  e8:	48 8b 14 24          	mov    rdx,QWORD PTR [rsp]
  ec:	48 98                	cdqe
  ee:	48 29 c7             	sub    rdi,rax
  f1:	48 8d 04 5f          	lea    rax,[rdi+rbx*2]
  f5:	48 8d 04 c2          	lea    rax,[rdx+rax*8]
  f9:	80 78 04 00          	cmp    BYTE PTR [rax+0x4],0x0
  fd:	75 a1                	jne    a0 <append_history+0xa0>
  ff:	4d 39 f7             	cmp    r15,r14
 102:	75 20                	jne    124 <append_history+0x124>
 104:	eb 2b                	jmp    131 <append_history+0x131>
 106:	66 66 2e 0f 1f 84 00 00 00 00 00 	data16 cs nop WORD PTR [rax+rax*1+0x0]
 111:	66 66 2e 0f 1f 84 00 00 00 00 00 	data16 cs nop WORD PTR [rax+rax*1+0x0]
 11c:	0f 1f 40 00          	nop    DWORD PTR [rax+0x0]
 120:	49 83 c5 08          	add    r13,0x8
 124:	41 c6 47 04 00       	mov    BYTE PTR [r15+0x4],0x0
 129:	4d 89 ef             	mov    r15,r13
 12c:	4d 39 f5             	cmp    r13,r14
 12f:	75 ef                	jne    120 <append_history+0x120>
 131:	48 83 c4 28          	add    rsp,0x28
 135:	31 c0                	xor    eax,eax
 137:	5b                   	pop    rbx
 138:	5d                   	pop    rbp
 139:	41 5c                	pop    r12
 13b:	41 5d                	pop    r13
 13d:	41 5e                	pop    r14
 13f:	41 5f                	pop    r15
 141:	c3                   	ret
 142:	66 0f 1f 44 00 00    	nop    WORD PTR [rax+rax*1+0x0]
 148:	48 8b 47 08          	mov    rax,QWORD PTR [rdi+0x8]
 14c:	48 8b 57 10          	mov    rdx,QWORD PTR [rdi+0x10]
 150:	48 89 04 24          	mov    QWORD PTR [rsp],rax
 154:	48 c1 e0 03          	shl    rax,0x3
 158:	48 c1 f8 03          	sar    rax,0x3
 15c:	48 89 54 24 18       	mov    QWORD PTR [rsp+0x18],rdx
 161:	48 29 d0             	sub    rax,rdx
 164:	48 83 f8 40          	cmp    rax,0x40
 168:	76 c7                	jbe    131 <append_history+0x131>
 16a:	48 8b 07             	mov    rax,QWORD PTR [rdi]
 16d:	41 bc 40 00 00 00    	mov    r12d,0x40
 173:	4c 8d 3c d0          	lea    r15,[rax+rdx*8]
 177:	48 89 04 24          	mov    QWORD PTR [rsp],rax
 17b:	41 89 37             	mov    DWORD PTR [r15],esi
 17e:	41 c6 47 04 01       	mov    BYTE PTR [r15+0x4],0x1
 183:	e9 fb fe ff ff       	jmp    83 <append_history+0x83>
 188:	0f 1f 84 00 00 00 00 00 	nop    DWORD PTR [rax+rax*1+0x0]
 190:	49 8d 4c 24 02       	lea    rcx,[r12+0x2]
 195:	48 8b 44 24 18       	mov    rax,QWORD PTR [rsp+0x18]
 19a:	48 83 c5 01          	add    rbp,0x1
 19e:	48 01 c8             	add    rax,rcx
 1a1:	48 89 c1             	mov    rcx,rax
 1a4:	48 8b 44 24 10       	mov    rax,QWORD PTR [rsp+0x10]
 1a9:	48 89 48 10          	mov    QWORD PTR [rax+0x10],rcx
 1ad:	48 89 68 18          	mov    QWORD PTR [rax+0x18],rbp
 1b1:	48 83 c4 28          	add    rsp,0x28
 1b5:	b8 01 00 00 00       	mov    eax,0x1
 1ba:	5b                   	pop    rbx
 1bb:	5d                   	pop    rbp
 1bc:	41 5c                	pop    r12
 1be:	41 5d                	pop    r13
 1c0:	41 5e                	pop    r14
 1c2:	41 5f                	pop    r15
 1c4:	c3                   	ret
 1c5:	b9 01 00 00 00       	mov    ecx,0x1
 1ca:	eb c9                	jmp    195 <append_history+0x195>
