0000000000000000 <append_history>:
   0:	48 83 ec 38          	sub    rsp,0x38
   4:	89 74 24 14          	mov    DWORD PTR [rsp+0x14],esi
   8:	48 8b 37             	mov    rsi,QWORD PTR [rdi]
   b:	48 8b 57 08          	mov    rdx,QWORD PTR [rdi+0x8]
   f:	48 8d 4f 10          	lea    rcx,[rdi+0x10]
  13:	4c 8d 47 18          	lea    r8,[rdi+0x18]
  17:	48 8d 44 24 13       	lea    rax,[rsp+0x13]
  1c:	48 89 04 24          	mov    QWORD PTR [rsp],rax
  20:	48 8d 7c 24 18       	lea    rdi,[rsp+0x18]
  25:	4c 8d 4c 24 14       	lea    r9,[rsp+0x14]
  2a:	e8 00 00 00 00       	call   2f <append_history+0x2f>	2b: R_X86_64_PLT32	_ZN6webcpp9intrusive5trees13growth_traitsINS0_11append_onlyENS0_17postorder_storageEE6appendIj7combineQrQRKT0_RKT__XclfL0p_tlmEfL0p0_fL0p0_ERSt7same_asIN5boost6system6resultISB_NSG_10error_codeEEEEEEENSH_IvSI_EESt4spanISt8optionalISB_ELm18446744073709551615EERmSP_OSB_SA_-0x4
  2f:	80 7c 24 30 01       	cmp    BYTE PTR [rsp+0x30],0x1
  34:	0f 94 c0             	sete   al
  37:	48 83 c4 38          	add    rsp,0x38
  3b:	c3                   	ret
