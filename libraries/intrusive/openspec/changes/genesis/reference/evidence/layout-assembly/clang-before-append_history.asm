0000000000000000 <append_history>:
   0:	48 83 ec 28          	sub    rsp,0x28
   4:	89 f2                	mov    edx,esi
   6:	48 89 fe             	mov    rsi,rdi
   9:	48 8d 7c 24 08       	lea    rdi,[rsp+0x8]
   e:	48 8d 4c 24 07       	lea    rcx,[rsp+0x7]
  13:	e8 00 00 00 00       	call   18 <append_history+0x18>	14: R_X86_64_PLT32	_ZN6webcpp9intrusive3mmrIjE6appendI7combineQrQRKTL0__RKT__XclfL0p_tlmEfL0p0_fL0p0_ERSt7same_asIN5boost6system6resultIS8_NSD_10error_codeEEEEEEENSE_IvSF_EEjSA_-0x4
  18:	80 7c 24 20 01       	cmp    BYTE PTR [rsp+0x20],0x1
  1d:	0f 94 c0             	sete   al
  20:	48 83 c4 28          	add    rsp,0x28
  24:	c3                   	ret
