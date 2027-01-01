0000000000000000 <read_inorder_columns>:
   0:	48 8b 4f 20          	mov    rcx,QWORD PTR [rdi+0x20]
   4:	31 c0                	xor    eax,eax
   6:	48 85 c9             	test   rcx,rcx
   9:	74 2c                	je     37 <read_inorder_columns+0x37>
   b:	48 8d 0c 4d ff ff ff ff 	lea    rcx,[rcx*2-0x1]
  13:	48 39 f1             	cmp    rcx,rsi
  16:	76 1f                	jbe    37 <read_inorder_columns+0x37>
  18:	48 8b 47 10          	mov    rax,QWORD PTR [rdi+0x10]
  1c:	80 3c 30 00          	cmp    BYTE PTR [rax+rsi*1],0x0
  20:	74 03                	je     25 <read_inorder_columns+0x25>
  22:	31 c0                	xor    eax,eax
  24:	c3                   	ret
  25:	48 8b 0f             	mov    rcx,QWORD PTR [rdi]
  28:	48 8d 14 f1          	lea    rdx,[rcx+rsi*8]
  2c:	31 c0                	xor    eax,eax
  2e:	80 7c f1 04 00       	cmp    BYTE PTR [rcx+rsi*8+0x4],0x0
  33:	48 0f 45 c2          	cmovne rax,rdx
  37:	c3                   	ret
