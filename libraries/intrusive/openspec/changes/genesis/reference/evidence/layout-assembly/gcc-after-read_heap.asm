0000000000000000 <read_heap>:
   0:	48 8b 4f 10          	mov    rcx,QWORD PTR [rdi+0x10]
   4:	48 89 f8             	mov    rax,rdi
   7:	48 85 c9             	test   rcx,rcx
   a:	74 4c                	je     58 <read_heap+0x58>
   c:	48 8d 54 09 ff       	lea    rdx,[rcx+rcx*1-0x1]
  11:	48 39 d6             	cmp    rsi,rdx
  14:	73 42                	jae    58 <read_heap+0x58>
  16:	48 89 f2             	mov    rdx,rsi
  19:	f3 48 0f bc c9       	tzcnt  rcx,rcx
  1e:	bf 01 00 00 00       	mov    edi,0x1
  23:	48 8b 00             	mov    rax,QWORD PTR [rax]
  26:	48 f7 d2             	not    rdx
  29:	f3 48 0f bc d2       	tzcnt  rdx,rdx
  2e:	29 d1                	sub    ecx,edx
  30:	48 d3 e7             	shl    rdi,cl
  33:	89 d1                	mov    ecx,edx
  35:	48 d3 ee             	shr    rsi,cl
  38:	48 d1 ee             	shr    rsi,1
  3b:	48 8d 54 37 ff       	lea    rdx,[rdi+rsi*1-0x1]
  40:	48 8d 14 52          	lea    rdx,[rdx+rdx*2]
  44:	48 8d 04 90          	lea    rax,[rax+rdx*4]
  48:	80 78 08 00          	cmp    BYTE PTR [rax+0x8],0x0
  4c:	75 0a                	jne    58 <read_heap+0x58>
  4e:	80 78 04 00          	cmp    BYTE PTR [rax+0x4],0x0
  52:	74 04                	je     58 <read_heap+0x58>
  54:	c3                   	ret
  55:	0f 1f 00             	nop    DWORD PTR [rax]
  58:	31 c0                	xor    eax,eax
  5a:	c3                   	ret
