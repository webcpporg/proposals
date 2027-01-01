0000000000000000 <read_heap>:
   0:	48 8b 4f 10          	mov    rcx,QWORD PTR [rdi+0x10]
   4:	48 89 fa             	mov    rdx,rdi
   7:	45 31 c0             	xor    r8d,r8d
   a:	48 85 c9             	test   rcx,rcx
   d:	74 4c                	je     5b <read_heap+0x5b>
   f:	48 8d 44 09 ff       	lea    rax,[rcx+rcx*1-0x1]
  14:	48 39 c6             	cmp    rsi,rax
  17:	73 42                	jae    5b <read_heap+0x5b>
  19:	31 c0                	xor    eax,eax
  1b:	bf 01 00 00 00       	mov    edi,0x1
  20:	f3 48 0f bc c1       	tzcnt  rax,rcx
  25:	48 89 f1             	mov    rcx,rsi
  28:	48 f7 d1             	not    rcx
  2b:	f3 48 0f bc c9       	tzcnt  rcx,rcx
  30:	29 c8                	sub    eax,ecx
  32:	48 d3 ee             	shr    rsi,cl
  35:	89 c1                	mov    ecx,eax
  37:	48 d1 ee             	shr    rsi,1
  3a:	48 d3 e7             	shl    rdi,cl
  3d:	48 8d 44 3e ff       	lea    rax,[rsi+rdi*1-0x1]
  42:	48 8d 0c 40          	lea    rcx,[rax+rax*2]
  46:	48 8b 02             	mov    rax,QWORD PTR [rdx]
  49:	48 8d 04 88          	lea    rax,[rax+rcx*4]
  4d:	80 78 08 00          	cmp    BYTE PTR [rax+0x8],0x0
  51:	75 08                	jne    5b <read_heap+0x5b>
  53:	80 78 04 00          	cmp    BYTE PTR [rax+0x4],0x0
  57:	4c 0f 45 c0          	cmovne r8,rax
  5b:	4c 89 c0             	mov    rax,r8
  5e:	c3                   	ret
