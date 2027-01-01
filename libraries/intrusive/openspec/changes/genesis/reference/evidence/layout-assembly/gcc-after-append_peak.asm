0000000000000000 <append_peak>:
   0:	48 8b 4f 08          	mov    rcx,QWORD PTR [rdi+0x8]
   4:	48 8b 57 10          	mov    rdx,QWORD PTR [rdi+0x10]
   8:	48 89 f8             	mov    rax,rdi
   b:	48 83 f9 3f          	cmp    rcx,0x3f
   f:	77 1f                	ja     30 <append_peak+0x30>
  11:	48 83 fa ff          	cmp    rdx,0xffffffffffffffff
  15:	74 11                	je     28 <append_peak+0x28>
  17:	bf 01 00 00 00       	mov    edi,0x1
  1c:	48 d3 e7             	shl    rdi,cl
  1f:	48 83 ef 01          	sub    rdi,0x1
  23:	48 39 fa             	cmp    rdx,rdi
  26:	72 0e                	jb     36 <append_peak+0x36>
  28:	31 c0                	xor    eax,eax
  2a:	c3                   	ret
  2b:	0f 1f 44 00 00       	nop    DWORD PTR [rax+rax*1+0x0]
  30:	48 83 fa ff          	cmp    rdx,0xffffffffffffffff
  34:	74 f2                	je     28 <append_peak+0x28>
  36:	48 89 d7             	mov    rdi,rdx
  39:	48 f7 d7             	not    rdi
  3c:	f3 48 0f bc ff       	tzcnt  rdi,rdi
  41:	4c 63 cf             	movsxd r9,edi
  44:	85 ff                	test   edi,edi
  46:	0f 84 7c 00 00 00    	je     c8 <append_peak+0xc8>
  4c:	4c 8b 00             	mov    r8,QWORD PTR [rax]
  4f:	31 ff                	xor    edi,edi
  51:	48 39 f9             	cmp    rcx,rdi
  54:	74 d2                	je     28 <append_peak+0x28>
  56:	41 80 7c f8 04 00    	cmp    BYTE PTR [r8+rdi*8+0x4],0x0
  5c:	74 ca                	je     28 <append_peak+0x28>
  5e:	41 03 34 f8          	add    esi,DWORD PTR [r8+rdi*8]
  62:	48 83 c7 01          	add    rdi,0x1
  66:	4c 39 cf             	cmp    rdi,r9
  69:	75 e6                	jne    51 <append_peak+0x51>
  6b:	49 8d 0c f8          	lea    rcx,[r8+rdi*8]
  6f:	89 31                	mov    DWORD PTR [rcx],esi
  71:	48 89 ce             	mov    rsi,rcx
  74:	4c 29 c6             	sub    rsi,r8
  77:	c6 41 04 01          	mov    BYTE PTR [rcx+0x4],0x1
  7b:	83 e6 08             	and    esi,0x8
  7e:	74 20                	je     a0 <append_peak+0xa0>
  80:	41 c6 40 04 00       	mov    BYTE PTR [r8+0x4],0x0
  85:	49 83 c0 08          	add    r8,0x8
  89:	4c 39 c1             	cmp    rcx,r8
  8c:	74 25                	je     b3 <append_peak+0xb3>
  8e:	66 66 2e 0f 1f 84 00 00 00 00 00 	data16 cs nop WORD PTR [rax+rax*1+0x0]
  99:	0f 1f 80 00 00 00 00 	nop    DWORD PTR [rax+0x0]
  a0:	41 c6 40 04 00       	mov    BYTE PTR [r8+0x4],0x0
  a5:	49 83 c0 10          	add    r8,0x10
  a9:	41 c6 40 fc 00       	mov    BYTE PTR [r8-0x4],0x0
  ae:	4c 39 c1             	cmp    rcx,r8
  b1:	75 ed                	jne    a0 <append_peak+0xa0>
  b3:	48 83 c2 01          	add    rdx,0x1
  b7:	48 89 50 10          	mov    QWORD PTR [rax+0x10],rdx
  bb:	b8 01 00 00 00       	mov    eax,0x1
  c0:	c3                   	ret
  c1:	0f 1f 80 00 00 00 00 	nop    DWORD PTR [rax+0x0]
  c8:	48 8b 08             	mov    rcx,QWORD PTR [rax]
  cb:	89 31                	mov    DWORD PTR [rcx],esi
  cd:	c6 41 04 01          	mov    BYTE PTR [rcx+0x4],0x1
  d1:	eb e0                	jmp    b3 <append_peak+0xb3>
