0000000000000000 <first_peak>:
   0:	48 8b 47 10          	mov    rax,QWORD PTR [rdi+0x10]
   4:	48 85 c0             	test   rax,rax
   7:	74 0b                	je     14 <first_peak+0x14>
   9:	48 0f bd c0          	bsr    rax,rax
   d:	48 8b 0f             	mov    rcx,QWORD PTR [rdi]
  10:	8b 04 c1             	mov    eax,DWORD PTR [rcx+rax*8]
  13:	c3                   	ret
  14:	31 c0                	xor    eax,eax
  16:	c3                   	ret
