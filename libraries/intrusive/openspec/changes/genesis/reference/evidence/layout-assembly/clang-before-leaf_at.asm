0000000000000000 <leaf_at>:
   0:	31 c0                	xor    eax,eax
   2:	48 3b 77 18          	cmp    rsi,QWORD PTR [rdi+0x18]
   6:	73 66                	jae    6e <leaf_at+0x6e>
   8:	48 8d 04 36          	lea    rax,[rsi+rsi*1]
   c:	48 89 f1             	mov    rcx,rsi
   f:	48 d1 e9             	shr    rcx,1
  12:	48 ba 55 55 55 55 55 55 55 55 	movabs rdx,0x5555555555555555
  1c:	48 21 ca             	and    rdx,rcx
  1f:	48 29 d6             	sub    rsi,rdx
  22:	48 b9 33 33 33 33 33 33 33 33 	movabs rcx,0x3333333333333333
  2c:	48 89 f2             	mov    rdx,rsi
  2f:	48 21 ca             	and    rdx,rcx
  32:	48 c1 ee 02          	shr    rsi,0x2
  36:	48 21 ce             	and    rsi,rcx
  39:	48 01 d6             	add    rsi,rdx
  3c:	48 89 f1             	mov    rcx,rsi
  3f:	48 c1 e9 04          	shr    rcx,0x4
  43:	48 01 f1             	add    rcx,rsi
  46:	48 ba 0f 0f 0f 0f 0f 0f 0f 0f 	movabs rdx,0xf0f0f0f0f0f0f0f
  50:	48 21 ca             	and    rdx,rcx
  53:	48 b9 01 01 01 01 01 01 01 01 	movabs rcx,0x101010101010101
  5d:	48 0f af ca          	imul   rcx,rdx
  61:	48 c1 e9 38          	shr    rcx,0x38
  65:	48 29 c8             	sub    rax,rcx
  68:	48 8b 0f             	mov    rcx,QWORD PTR [rdi]
  6b:	8b 04 c1             	mov    eax,DWORD PTR [rcx+rax*8]
  6e:	c3                   	ret
