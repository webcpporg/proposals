0000000000000000 <read_heap_columns>:
   0:	48 8b 4f 20          	mov    rcx,QWORD PTR [rdi+0x20]
   4:	48 89 fa             	mov    rdx,rdi
   7:	48 85 c9             	test   rcx,rcx
   a:	74 54                	je     60 <read_heap_columns+0x60>
   c:	48 8d 44 09 ff       	lea    rax,[rcx+rcx*1-0x1]
  11:	48 39 c6             	cmp    rsi,rax
  14:	73 4a                	jae    60 <read_heap_columns+0x60>
  16:	31 c0                	xor    eax,eax
  18:	bf 01 00 00 00       	mov    edi,0x1
  1d:	f3 48 0f bc c1       	tzcnt  rax,rcx
  22:	48 89 f1             	mov    rcx,rsi
  25:	48 f7 d1             	not    rcx
  28:	f3 48 0f bc c9       	tzcnt  rcx,rcx
  2d:	29 c8                	sub    eax,ecx
  2f:	48 d3 ee             	shr    rsi,cl
  32:	89 c1                	mov    ecx,eax
  34:	48 d1 ee             	shr    rsi,1
  37:	48 8b 02             	mov    rax,QWORD PTR [rdx]
  3a:	48 8b 52 10          	mov    rdx,QWORD PTR [rdx+0x10]
  3e:	48 d3 e7             	shl    rdi,cl
  41:	48 01 fe             	add    rsi,rdi
  44:	80 7c 32 ff 00       	cmp    BYTE PTR [rdx+rsi*1-0x1],0x0
  49:	48 8d 44 f0 f8       	lea    rax,[rax+rsi*8-0x8]
  4e:	75 10                	jne    60 <read_heap_columns+0x60>
  50:	80 78 04 00          	cmp    BYTE PTR [rax+0x4],0x0
  54:	74 0a                	je     60 <read_heap_columns+0x60>
  56:	c3                   	ret
  57:	66 0f 1f 84 00 00 00 00 00 	nop    WORD PTR [rax+rax*1+0x0]
  60:	31 c0                	xor    eax,eax
  62:	c3                   	ret
