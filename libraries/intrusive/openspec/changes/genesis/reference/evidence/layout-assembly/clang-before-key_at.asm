0000000000000000 <key_at>:
   0:	48 8b 4f 18          	mov    rcx,QWORD PTR [rdi+0x18]
   4:	f6 c1 01             	test   cl,0x1
   7:	74 16                	je     1f <key_at+0x1f>
   9:	31 c0                	xor    eax,eax
   b:	48 83 f9 01          	cmp    rcx,0x1
   f:	0f 85 a8 00 00 00    	jne    bd <key_at+0xbd>
  15:	83 7f 08 00          	cmp    DWORD PTR [rdi+0x8],0x0
  19:	0f 85 9e 00 00 00    	jne    bd <key_at+0xbd>
  1f:	48 8b 57 38          	mov    rdx,QWORD PTR [rdi+0x38]
  23:	31 c0                	xor    eax,eax
  25:	48 83 fa ff          	cmp    rdx,0xffffffffffffffff
  29:	0f 84 8e 00 00 00    	je     bd <key_at+0xbd>
  2f:	48 8b 0f             	mov    rcx,QWORD PTR [rdi]
  32:	48 8b 49 08          	mov    rcx,QWORD PTR [rcx+0x8]
  36:	48 8d 14 52          	lea    rdx,[rdx+rdx*2]
  3a:	48 8d 14 d1          	lea    rdx,[rcx+rdx*8]
  3e:	89 f7                	mov    edi,esi
  40:	40 80 e7 01          	and    dil,0x1
  44:	40 0f b6 ff          	movzx  edi,dil
  48:	48 8b 54 fa 08       	mov    rdx,QWORD PTR [rdx+rdi*8+0x8]
  4d:	48 83 fa ff          	cmp    rdx,0xffffffffffffffff
  51:	74 6a                	je     bd <key_at+0xbd>
  53:	89 f7                	mov    edi,esi
  55:	40 d0 ef             	shr    dil,1
  58:	48 8d 14 52          	lea    rdx,[rdx+rdx*2]
  5c:	48 8d 14 d1          	lea    rdx,[rcx+rdx*8]
  60:	40 80 e7 01          	and    dil,0x1
  64:	40 0f b6 ff          	movzx  edi,dil
  68:	48 8b 54 fa 08       	mov    rdx,QWORD PTR [rdx+rdi*8+0x8]
  6d:	48 83 fa ff          	cmp    rdx,0xffffffffffffffff
  71:	74 4a                	je     bd <key_at+0xbd>
  73:	40 c0 ee 02          	shr    sil,0x2
  77:	48 8d 14 52          	lea    rdx,[rdx+rdx*2]
  7b:	48 8d 14 d1          	lea    rdx,[rcx+rdx*8]
  7f:	40 80 e6 01          	and    sil,0x1
  83:	40 0f b6 f6          	movzx  esi,sil
  87:	48 8b 54 f2 08       	mov    rdx,QWORD PTR [rdx+rsi*8+0x8]
  8c:	48 83 fa ff          	cmp    rdx,0xffffffffffffffff
  90:	74 2b                	je     bd <key_at+0xbd>
  92:	48 8d 14 52          	lea    rdx,[rdx+rdx*2]
  96:	80 7c d1 04 00       	cmp    BYTE PTR [rcx+rdx*8+0x4],0x0
  9b:	74 07                	je     a4 <key_at+0xa4>
  9d:	48 8d 04 d1          	lea    rax,[rcx+rdx*8]
  a1:	8b 00                	mov    eax,DWORD PTR [rax]
  a3:	c3                   	ret
  a4:	48 8b 0d 00 00 00 00 	mov    rcx,QWORD PTR [rip+0x0]        # ab <key_at+0xab>	a7: R_X86_64_PC32	_ZN6webcpp9intrusive6detail17structural_errorsE+0x4
  ab:	48 d1 e9             	shr    rcx,1
  ae:	48 ba e8 6f bf 12 bd 88 55 59 	movabs rdx,0x595588bd12bf6fe8
  b8:	48 39 d1             	cmp    rcx,rdx
  bb:	75 01                	jne    be <key_at+0xbe>
  bd:	c3                   	ret
  be:	50                   	push   rax
  bf:	48 8b 05 00 00 00 00 	mov    rax,QWORD PTR [rip+0x0]        # c6 <key_at+0xc6>	c2: R_X86_64_PC32	_ZN6webcpp9intrusive6detail17structural_errorsE-0x4
  c6:	48 8d 3d 00 00 00 00 	lea    rdi,[rip+0x0]        # cd <key_at+0xcd>	c9: R_X86_64_PC32	_ZN6webcpp9intrusive6detail17structural_errorsE-0x4
  cd:	be 03 00 00 00       	mov    esi,0x3
  d2:	ff 50 30             	call   QWORD PTR [rax+0x30]
  d5:	31 c0                	xor    eax,eax
  d7:	48 83 c4 08          	add    rsp,0x8
  db:	c3                   	ret
