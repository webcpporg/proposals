0000000000000000 <leaf_at>:
   0:	48 3b 77 18          	cmp    rsi,QWORD PTR [rdi+0x18]
   4:	73 2a                	jae    30 <leaf_at+0x30>
   6:	55                   	push   rbp
   7:	48 89 fd             	mov    rbp,rdi
   a:	48 89 f7             	mov    rdi,rsi
   d:	53                   	push   rbx
   e:	48 89 f3             	mov    rbx,rsi
  11:	48 01 db             	add    rbx,rbx
  14:	48 83 ec 08          	sub    rsp,0x8
  18:	e8 00 00 00 00       	call   1d <leaf_at+0x1d>	19: R_X86_64_PLT32	__popcountdi2-0x4
  1d:	48 98                	cdqe
  1f:	48 29 c3             	sub    rbx,rax
  22:	48 8b 45 00          	mov    rax,QWORD PTR [rbp+0x0]
  26:	8b 04 d8             	mov    eax,DWORD PTR [rax+rbx*8]
  29:	48 83 c4 08          	add    rsp,0x8
  2d:	5b                   	pop    rbx
  2e:	5d                   	pop    rbp
  2f:	c3                   	ret
  30:	31 c0                	xor    eax,eax
  32:	c3                   	ret
