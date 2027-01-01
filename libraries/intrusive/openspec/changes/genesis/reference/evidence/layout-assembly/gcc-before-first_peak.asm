0000000000000000 <first_peak>:
   0:	48 8b 47 10          	mov    rax,QWORD PTR [rdi+0x10]
   4:	31 d2                	xor    edx,edx
   6:	48 85 c0             	test   rax,rax
   9:	74 0c                	je     17 <first_peak+0x17>
   b:	48 8b 17             	mov    rdx,QWORD PTR [rdi]
   e:	48 0f bd c0          	bsr    rax,rax
  12:	48 98                	cdqe
  14:	8b 14 c2             	mov    edx,DWORD PTR [rdx+rax*8]
  17:	89 d0                	mov    eax,edx
  19:	c3                   	ret
