0000000000000000 <append_peak>:
   0:	50                   	push   rax
   1:	48 8b 47 10          	mov    rax,QWORD PTR [rdi+0x10]
   5:	48 83 f8 ff          	cmp    rax,0xffffffffffffffff
   9:	0f 84 ec 00 00 00    	je     fb <append_peak+0xfb>
   f:	48 8b 4f 08          	mov    rcx,QWORD PTR [rdi+0x8]
  13:	48 c7 c2 ff ff ff ff 	mov    rdx,0xffffffffffffffff
  1a:	49 c7 c0 ff ff ff ff 	mov    r8,0xffffffffffffffff
  21:	49 d3 e0             	shl    r8,cl
  24:	48 83 f9 40          	cmp    rcx,0x40
  28:	49 f7 d0             	not    r8
  2b:	4c 0f 43 c2          	cmovae r8,rdx
  2f:	4c 39 c0             	cmp    rax,r8
  32:	0f 83 e3 00 00 00    	jae    11b <append_peak+0x11b>
  38:	48 89 c2             	mov    rdx,rax
  3b:	48 f7 d2             	not    rdx
  3e:	f3 4c 0f bc c2       	tzcnt  r8,rdx
  43:	48 8b 17             	mov    rdx,QWORD PTR [rdi]
  46:	4d 85 c0             	test   r8,r8
  49:	0f 84 1c 01 00 00    	je     16b <append_peak+0x16b>
  4f:	45 31 c9             	xor    r9d,r9d
  52:	66 66 66 66 66 2e 0f 1f 84 00 00 00 00 00 	data16 data16 data16 data16 cs nop WORD PTR [rax+rax*1+0x0]
  60:	4c 39 c9             	cmp    rcx,r9
  63:	0f 84 e5 00 00 00    	je     14e <append_peak+0x14e>
  69:	42 80 7c ca 04 00    	cmp    BYTE PTR [rdx+r9*8+0x4],0x0
  6f:	0f 84 d9 00 00 00    	je     14e <append_peak+0x14e>
  75:	42 03 34 ca          	add    esi,DWORD PTR [rdx+r9*8]
  79:	49 ff c1             	inc    r9
  7c:	4d 39 c8             	cmp    r8,r9
  7f:	75 df                	jne    60 <append_peak+0x60>
  81:	41 c1 e0 03          	shl    r8d,0x3
  85:	42 89 34 02          	mov    DWORD PTR [rdx+r8*1],esi
  89:	42 c6 44 02 04 01    	mov    BYTE PTR [rdx+r8*1+0x4],0x1
  8f:	49 8d 70 f8          	lea    rsi,[r8-0x8]
  93:	41 89 f1             	mov    r9d,esi
  96:	41 c1 e9 03          	shr    r9d,0x3
  9a:	41 ff c1             	inc    r9d
  9d:	48 89 d1             	mov    rcx,rdx
  a0:	41 83 e1 07          	and    r9d,0x7
  a4:	74 18                	je     be <append_peak+0xbe>
  a6:	41 c1 e1 03          	shl    r9d,0x3
  aa:	48 89 d1             	mov    rcx,rdx
  ad:	0f 1f 00             	nop    DWORD PTR [rax]
  b0:	c6 41 04 00          	mov    BYTE PTR [rcx+0x4],0x0
  b4:	48 83 c1 08          	add    rcx,0x8
  b8:	49 83 c1 f8          	add    r9,0xfffffffffffffff8
  bc:	75 f2                	jne    b0 <append_peak+0xb0>
  be:	83 fe 38             	cmp    esi,0x38
  c1:	0f 82 aa 00 00 00    	jb     171 <append_peak+0x171>
  c7:	4c 01 c2             	add    rdx,r8
  ca:	66 0f 1f 44 00 00    	nop    WORD PTR [rax+rax*1+0x0]
  d0:	c6 41 04 00          	mov    BYTE PTR [rcx+0x4],0x0
  d4:	c6 41 0c 00          	mov    BYTE PTR [rcx+0xc],0x0
  d8:	c6 41 14 00          	mov    BYTE PTR [rcx+0x14],0x0
  dc:	c6 41 1c 00          	mov    BYTE PTR [rcx+0x1c],0x0
  e0:	c6 41 24 00          	mov    BYTE PTR [rcx+0x24],0x0
  e4:	c6 41 2c 00          	mov    BYTE PTR [rcx+0x2c],0x0
  e8:	c6 41 34 00          	mov    BYTE PTR [rcx+0x34],0x0
  ec:	c6 41 3c 00          	mov    BYTE PTR [rcx+0x3c],0x0
  f0:	48 83 c1 40          	add    rcx,0x40
  f4:	48 39 d1             	cmp    rcx,rdx
  f7:	75 d7                	jne    d0 <append_peak+0xd0>
  f9:	eb 76                	jmp    171 <append_peak+0x171>
  fb:	48 8b 05 00 00 00 00 	mov    rax,QWORD PTR [rip+0x0]        # 102 <append_peak+0x102>	fe: R_X86_64_PC32	_ZN6webcpp9intrusive6detail17structural_errorsE+0x4
 102:	48 d1 e8             	shr    rax,1
 105:	be 04 00 00 00       	mov    esi,0x4
 10a:	48 b9 e8 6f bf 12 bd 88 55 59 	movabs rcx,0x595588bd12bf6fe8
 114:	48 39 c8             	cmp    rax,rcx
 117:	75 20                	jne    139 <append_peak+0x139>
 119:	eb 4c                	jmp    167 <append_peak+0x167>
 11b:	48 8b 05 00 00 00 00 	mov    rax,QWORD PTR [rip+0x0]        # 122 <append_peak+0x122>	11e: R_X86_64_PC32	_ZN6webcpp9intrusive6detail17structural_errorsE+0x4
 122:	48 d1 e8             	shr    rax,1
 125:	be 02 00 00 00       	mov    esi,0x2
 12a:	48 b9 e8 6f bf 12 bd 88 55 59 	movabs rcx,0x595588bd12bf6fe8
 134:	48 39 c8             	cmp    rax,rcx
 137:	74 2e                	je     167 <append_peak+0x167>
 139:	48 8b 05 00 00 00 00 	mov    rax,QWORD PTR [rip+0x0]        # 140 <append_peak+0x140>	13c: R_X86_64_PC32	_ZN6webcpp9intrusive6detail17structural_errorsE-0x4
 140:	48 8d 3d 00 00 00 00 	lea    rdi,[rip+0x0]        # 147 <append_peak+0x147>	143: R_X86_64_PC32	_ZN6webcpp9intrusive6detail17structural_errorsE-0x4
 147:	ff 50 30             	call   QWORD PTR [rax+0x30]
 14a:	31 c0                	xor    eax,eax
 14c:	59                   	pop    rcx
 14d:	c3                   	ret
 14e:	48 8b 05 00 00 00 00 	mov    rax,QWORD PTR [rip+0x0]        # 155 <append_peak+0x155>	151: R_X86_64_PC32	_ZN6webcpp9intrusive6detail17structural_errorsE+0x4
 155:	48 d1 e8             	shr    rax,1
 158:	48 b9 e8 6f bf 12 bd 88 55 59 	movabs rcx,0x595588bd12bf6fe8
 162:	48 39 c8             	cmp    rax,rcx
 165:	75 15                	jne    17c <append_peak+0x17c>
 167:	31 c0                	xor    eax,eax
 169:	59                   	pop    rcx
 16a:	c3                   	ret
 16b:	89 32                	mov    DWORD PTR [rdx],esi
 16d:	c6 42 04 01          	mov    BYTE PTR [rdx+0x4],0x1
 171:	48 ff c0             	inc    rax
 174:	48 89 47 10          	mov    QWORD PTR [rdi+0x10],rax
 178:	b0 01                	mov    al,0x1
 17a:	59                   	pop    rcx
 17b:	c3                   	ret
 17c:	48 8b 05 00 00 00 00 	mov    rax,QWORD PTR [rip+0x0]        # 183 <append_peak+0x183>	17f: R_X86_64_PC32	_ZN6webcpp9intrusive6detail17structural_errorsE-0x4
 183:	48 8d 3d 00 00 00 00 	lea    rdi,[rip+0x0]        # 18a <append_peak+0x18a>	186: R_X86_64_PC32	_ZN6webcpp9intrusive6detail17structural_errorsE-0x4
 18a:	be 03 00 00 00       	mov    esi,0x3
 18f:	ff 50 30             	call   QWORD PTR [rax+0x30]
 192:	31 c0                	xor    eax,eax
 194:	59                   	pop    rcx
 195:	c3                   	ret
