0000000000000000 <read_heap_columns>:
   0:	48 8b 4f 20          	mov    rcx,QWORD PTR [rdi+0x20]
   4:	31 c0                	xor    eax,eax
   6:	48 85 c9             	test   rcx,rcx
   9:	74 5e                	je     69 <read_heap_columns+0x69>
   b:	48 8d 14 4d ff ff ff ff 	lea    rdx,[rcx*2-0x1]
  13:	48 39 f2             	cmp    rdx,rsi
  16:	76 51                	jbe    69 <read_heap_columns+0x69>
  18:	f3 48 0f bc c9       	tzcnt  rcx,rcx
  1d:	48 89 f0             	mov    rax,rsi
  20:	48 f7 d0             	not    rax
  23:	ba 40 00 00 00       	mov    edx,0x40
  28:	f3 48 0f bc d0       	tzcnt  rdx,rax
  2d:	29 d1                	sub    ecx,edx
  2f:	48 c7 c2 ff ff ff ff 	mov    rdx,0xffffffffffffffff
  36:	48 d3 e2             	shl    rdx,cl
  39:	48 f7 d2             	not    rdx
  3c:	f3 48 0f bc c8       	tzcnt  rcx,rax
  41:	48 d3 ee             	shr    rsi,cl
  44:	48 d1 ee             	shr    rsi,1
  47:	48 01 d6             	add    rsi,rdx
  4a:	48 8b 47 10          	mov    rax,QWORD PTR [rdi+0x10]
  4e:	80 3c 30 00          	cmp    BYTE PTR [rax+rsi*1],0x0
  52:	74 03                	je     57 <read_heap_columns+0x57>
  54:	31 c0                	xor    eax,eax
  56:	c3                   	ret
  57:	48 8b 0f             	mov    rcx,QWORD PTR [rdi]
  5a:	48 8d 14 f1          	lea    rdx,[rcx+rsi*8]
  5e:	31 c0                	xor    eax,eax
  60:	80 7c f1 04 00       	cmp    BYTE PTR [rcx+rsi*8+0x4],0x0
  65:	48 0f 45 c2          	cmovne rax,rdx
  69:	c3                   	ret
