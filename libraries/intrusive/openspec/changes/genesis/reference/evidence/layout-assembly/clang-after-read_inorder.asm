0000000000000000 <read_inorder>:
   0:	48 8b 4f 10          	mov    rcx,QWORD PTR [rdi+0x10]
   4:	31 c0                	xor    eax,eax
   6:	48 85 c9             	test   rcx,rcx
   9:	74 2c                	je     37 <read_inorder+0x37>
   b:	48 8d 0c 4d ff ff ff ff 	lea    rcx,[rcx*2-0x1]
  13:	48 39 f1             	cmp    rcx,rsi
  16:	76 1f                	jbe    37 <read_inorder+0x37>
  18:	48 8b 07             	mov    rax,QWORD PTR [rdi]
  1b:	48 8d 0c 76          	lea    rcx,[rsi+rsi*2]
  1f:	80 7c 88 08 00       	cmp    BYTE PTR [rax+rcx*4+0x8],0x0
  24:	74 03                	je     29 <read_inorder+0x29>
  26:	31 c0                	xor    eax,eax
  28:	c3                   	ret
  29:	48 8d 0c 88          	lea    rcx,[rax+rcx*4]
  2d:	31 c0                	xor    eax,eax
  2f:	80 79 04 00          	cmp    BYTE PTR [rcx+0x4],0x0
  33:	48 0f 45 c1          	cmovne rax,rcx
  37:	c3                   	ret
