0000000000000000 <key_at>:
   0:	48 8b 47 18          	mov    rax,QWORD PTR [rdi+0x18]
   4:	a8 01                	test   al,0x1
   6:	74 17                	je     1f <key_at+0x1f>
   8:	48 83 f8 01          	cmp    rax,0x1
   c:	74 0a                	je     18 <key_at+0x18>
   e:	31 d2                	xor    edx,edx
  10:	89 d0                	mov    eax,edx
  12:	c3                   	ret
  13:	0f 1f 44 00 00       	nop    DWORD PTR [rax+rax*1+0x0]
  18:	8b 47 08             	mov    eax,DWORD PTR [rdi+0x8]
  1b:	85 c0                	test   eax,eax
  1d:	75 ef                	jne    e <key_at+0xe>
  1f:	48 8b 47 38          	mov    rax,QWORD PTR [rdi+0x38]
  23:	48 8b 17             	mov    rdx,QWORD PTR [rdi]
  26:	48 83 f8 ff          	cmp    rax,0xffffffffffffffff
  2a:	74 e2                	je     e <key_at+0xe>
  2c:	48 8b 7a 08          	mov    rdi,QWORD PTR [rdx+0x8]
  30:	40 0f b6 f6          	movzx  esi,sil
  34:	31 d2                	xor    edx,edx
  36:	66 2e 0f 1f 84 00 00 00 00 00 	cs nop WORD PTR [rax+rax*1+0x0]
  40:	48 8d 04 40          	lea    rax,[rax+rax*2]
  44:	48 8d 0c c7          	lea    rcx,[rdi+rax*8]
  48:	31 c0                	xor    eax,eax
  4a:	0f a3 d6             	bt     esi,edx
  4d:	0f 92 c0             	setb   al
  50:	48 83 c2 01          	add    rdx,0x1
  54:	48 8b 44 c1 08       	mov    rax,QWORD PTR [rcx+rax*8+0x8]
  59:	48 83 fa 03          	cmp    rdx,0x3
  5d:	74 06                	je     65 <key_at+0x65>
  5f:	48 83 f8 ff          	cmp    rax,0xffffffffffffffff
  63:	75 db                	jne    40 <key_at+0x40>
  65:	31 d2                	xor    edx,edx
  67:	48 83 f8 ff          	cmp    rax,0xffffffffffffffff
  6b:	74 a3                	je     10 <key_at+0x10>
  6d:	48 8d 04 40          	lea    rax,[rax+rax*2]
  71:	48 8d 04 c7          	lea    rax,[rdi+rax*8]
  75:	80 78 04 00          	cmp    BYTE PTR [rax+0x4],0x0
  79:	74 93                	je     e <key_at+0xe>
  7b:	8b 10                	mov    edx,DWORD PTR [rax]
  7d:	89 d0                	mov    eax,edx
  7f:	c3                   	ret
