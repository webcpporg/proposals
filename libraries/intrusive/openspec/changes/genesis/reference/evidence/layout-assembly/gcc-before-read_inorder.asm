0000000000000000 <read_inorder>:
   0:	48 8b 47 10          	mov    rax,QWORD PTR [rdi+0x10]
   4:	31 d2                	xor    edx,edx
   6:	48 85 c0             	test   rax,rax
   9:	74 0a                	je     15 <read_inorder+0x15>
   b:	48 8d 44 00 ff       	lea    rax,[rax+rax*1-0x1]
  10:	48 39 c6             	cmp    rsi,rax
  13:	72 0b                	jb     20 <read_inorder+0x20>
  15:	48 89 d0             	mov    rax,rdx
  18:	c3                   	ret
  19:	0f 1f 80 00 00 00 00 	nop    DWORD PTR [rax+0x0]
  20:	48 8b 07             	mov    rax,QWORD PTR [rdi]
  23:	48 8d 0c 76          	lea    rcx,[rsi+rsi*2]
  27:	48 8d 04 88          	lea    rax,[rax+rcx*4]
  2b:	80 78 08 00          	cmp    BYTE PTR [rax+0x8],0x0
  2f:	75 e4                	jne    15 <read_inorder+0x15>
  31:	80 78 04 00          	cmp    BYTE PTR [rax+0x4],0x0
  35:	48 0f 45 d0          	cmovne rdx,rax
  39:	48 89 d0             	mov    rax,rdx
  3c:	c3                   	ret
