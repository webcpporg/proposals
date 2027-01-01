0000000000000000 <append_peak>:
   0:	4c 8b 47 10          	mov    r8,QWORD PTR [rdi+0x10]
   4:	48 89 f8             	mov    rax,rdi
   7:	89 f2                	mov    edx,esi
   9:	31 ff                	xor    edi,edi
   b:	49 83 f8 ff          	cmp    r8,0xffffffffffffffff
   f:	74 1b                	je     2c <append_peak+0x2c>
  11:	48 8b 48 08          	mov    rcx,QWORD PTR [rax+0x8]
  15:	48 83 f9 40          	cmp    rcx,0x40
  19:	74 15                	je     30 <append_peak+0x30>
  1b:	be 01 00 00 00       	mov    esi,0x1
  20:	48 d3 e6             	shl    rsi,cl
  23:	48 83 ee 01          	sub    rsi,0x1
  27:	49 39 f0             	cmp    r8,rsi
  2a:	72 04                	jb     30 <append_peak+0x30>
  2c:	89 f8                	mov    eax,edi
  2e:	c3                   	ret
  2f:	90                   	nop
  30:	4c 89 c6             	mov    rsi,r8
  33:	48 f7 d6             	not    rsi
  36:	f3 48 0f bc f6       	tzcnt  rsi,rsi
  3b:	4c 63 de             	movsxd r11,esi
  3e:	85 f6                	test   esi,esi
  40:	0f 84 8a 00 00 00    	je     d0 <append_peak+0xd0>
  46:	31 f6                	xor    esi,esi
  48:	48 39 f1             	cmp    rcx,rsi
  4b:	74 7b                	je     c8 <append_peak+0xc8>
  4d:	4c 8b 08             	mov    r9,QWORD PTR [rax]
  50:	4d 8d 14 f1          	lea    r10,[r9+rsi*8]
  54:	41 0f b6 7a 04       	movzx  edi,BYTE PTR [r10+0x4]
  59:	40 84 ff             	test   dil,dil
  5c:	74 ce                	je     2c <append_peak+0x2c>
  5e:	48 83 c6 01          	add    rsi,0x1
  62:	41 03 12             	add    edx,DWORD PTR [r10]
  65:	49 39 f3             	cmp    r11,rsi
  68:	75 de                	jne    48 <append_peak+0x48>
  6a:	4b 8d 0c d9          	lea    rcx,[r9+r11*8]
  6e:	89 11                	mov    DWORD PTR [rcx],edx
  70:	48 89 ca             	mov    rdx,rcx
  73:	4c 29 ca             	sub    rdx,r9
  76:	c6 41 04 01          	mov    BYTE PTR [rcx+0x4],0x1
  7a:	83 e2 08             	and    edx,0x8
  7d:	74 21                	je     a0 <append_peak+0xa0>
  7f:	41 c6 41 04 00       	mov    BYTE PTR [r9+0x4],0x0
  84:	49 83 c1 08          	add    r9,0x8
  88:	4c 39 c9             	cmp    rcx,r9
  8b:	74 26                	je     b3 <append_peak+0xb3>
  8d:	66 66 2e 0f 1f 84 00 00 00 00 00 	data16 cs nop WORD PTR [rax+rax*1+0x0]
  98:	0f 1f 84 00 00 00 00 00 	nop    DWORD PTR [rax+rax*1+0x0]
  a0:	41 c6 41 04 00       	mov    BYTE PTR [r9+0x4],0x0
  a5:	49 83 c1 10          	add    r9,0x10
  a9:	41 c6 41 fc 00       	mov    BYTE PTR [r9-0x4],0x0
  ae:	4c 39 c9             	cmp    rcx,r9
  b1:	75 ed                	jne    a0 <append_peak+0xa0>
  b3:	49 83 c0 01          	add    r8,0x1
  b7:	bf 01 00 00 00       	mov    edi,0x1
  bc:	4c 89 40 10          	mov    QWORD PTR [rax+0x10],r8
  c0:	e9 67 ff ff ff       	jmp    2c <append_peak+0x2c>
  c5:	0f 1f 00             	nop    DWORD PTR [rax]
  c8:	31 ff                	xor    edi,edi
  ca:	89 f8                	mov    eax,edi
  cc:	c3                   	ret
  cd:	0f 1f 00             	nop    DWORD PTR [rax]
  d0:	48 8b 08             	mov    rcx,QWORD PTR [rax]
  d3:	89 11                	mov    DWORD PTR [rcx],edx
  d5:	c6 41 04 01          	mov    BYTE PTR [rcx+0x4],0x1
  d9:	eb d8                	jmp    b3 <append_peak+0xb3>
