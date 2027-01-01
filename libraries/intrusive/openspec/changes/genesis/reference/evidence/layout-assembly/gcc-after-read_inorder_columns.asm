0000000000000000 <read_inorder_columns>:
   0:	48 8b 57 20          	mov    rdx,QWORD PTR [rdi+0x20]
   4:	31 c0                	xor    eax,eax
   6:	48 85 d2             	test   rdx,rdx
   9:	74 23                	je     2e <read_inorder_columns+0x2e>
   b:	48 8d 54 12 ff       	lea    rdx,[rdx+rdx*1-0x1]
  10:	48 39 d6             	cmp    rsi,rdx
  13:	73 19                	jae    2e <read_inorder_columns+0x2e>
  15:	48 8b 4f 10          	mov    rcx,QWORD PTR [rdi+0x10]
  19:	48 8b 17             	mov    rdx,QWORD PTR [rdi]
  1c:	80 3c 31 00          	cmp    BYTE PTR [rcx+rsi*1],0x0
  20:	48 8d 14 f2          	lea    rdx,[rdx+rsi*8]
  24:	75 08                	jne    2e <read_inorder_columns+0x2e>
  26:	80 7a 04 00          	cmp    BYTE PTR [rdx+0x4],0x0
  2a:	48 0f 45 c2          	cmovne rax,rdx
  2e:	c3                   	ret
