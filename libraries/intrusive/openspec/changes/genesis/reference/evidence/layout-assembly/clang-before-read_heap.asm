0000000000000000 <read_heap>:
   0:	48 8b 4f 10          	mov    rcx,QWORD PTR [rdi+0x10]
   4:	31 c0                	xor    eax,eax
   6:	48 85 c9             	test   rcx,rcx
   9:	74 63                	je     6e <read_heap+0x6e>
   b:	48 8d 14 4d ff ff ff ff 	lea    rdx,[rcx*2-0x1]
  13:	48 39 f2             	cmp    rdx,rsi
  16:	76 56                	jbe    6e <read_heap+0x6e>
  18:	f3 48 0f bc c9       	tzcnt  rcx,rcx
  1d:	48 89 f0             	mov    rax,rsi
  20:	48 f7 d0             	not    rax
  23:	ba 40 00 00 00       	mov    edx,0x40
  28:	f3 48 0f bc d0       	tzcnt  rdx,rax
  2d:	29 d1                	sub    ecx,edx
  2f:	48 c7 c2 ff ff ff ff 	mov    rdx,0xffffffffffffffff
  36:	48 d3 e2             	shl    rdx,cl
  39:	f3 48 0f bc c8       	tzcnt  rcx,rax
  3e:	48 d3 ee             	shr    rsi,cl
  41:	48 d1 ee             	shr    rsi,1
  44:	48 8d 04 76          	lea    rax,[rsi+rsi*2]
  48:	48 c1 e0 02          	shl    rax,0x2
  4c:	48 03 07             	add    rax,QWORD PTR [rdi]
  4f:	48 f7 d2             	not    rdx
  52:	48 8d 0c 52          	lea    rcx,[rdx+rdx*2]
  56:	80 7c 88 08 00       	cmp    BYTE PTR [rax+rcx*4+0x8],0x0
  5b:	74 03                	je     60 <read_heap+0x60>
  5d:	31 c0                	xor    eax,eax
  5f:	c3                   	ret
  60:	48 8d 0c 88          	lea    rcx,[rax+rcx*4]
  64:	31 c0                	xor    eax,eax
  66:	80 79 04 00          	cmp    BYTE PTR [rcx+0x4],0x0
  6a:	48 0f 45 c1          	cmovne rax,rcx
  6e:	c3                   	ret
