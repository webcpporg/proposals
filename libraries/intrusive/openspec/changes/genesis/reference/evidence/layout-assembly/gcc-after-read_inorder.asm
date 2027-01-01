0000000000000000 <read_inorder>:
   0:	48 8b 47 10          	mov    rax,QWORD PTR [rdi+0x10]
   4:	31 d2                	xor    edx,edx
   6:	48 85 c0             	test   rax,rax
   9:	74 23                	je     2e <read_inorder+0x2e>
   b:	48 8d 44 00 ff       	lea    rax,[rax+rax*1-0x1]
  10:	48 39 c6             	cmp    rsi,rax
  13:	73 19                	jae    2e <read_inorder+0x2e>
  15:	48 8b 07             	mov    rax,QWORD PTR [rdi]
  18:	48 8d 0c 76          	lea    rcx,[rsi+rsi*2]
  1c:	48 8d 04 88          	lea    rax,[rax+rcx*4]
  20:	80 78 08 00          	cmp    BYTE PTR [rax+0x8],0x0
  24:	75 08                	jne    2e <read_inorder+0x2e>
  26:	80 78 04 00          	cmp    BYTE PTR [rax+0x4],0x0
  2a:	48 0f 45 d0          	cmovne rdx,rax
  2e:	48 89 d0             	mov    rax,rdx
  31:	c3                   	ret
