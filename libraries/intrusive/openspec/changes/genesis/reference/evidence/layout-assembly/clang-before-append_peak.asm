0000000000000000 <append_peak>:
   0:	48 83 ec 28          	sub    rsp,0x28
   4:	48 89 f8             	mov    rax,rdi
   7:	89 74 24 04          	mov    DWORD PTR [rsp+0x4],esi
   b:	48 8d 7c 24 08       	lea    rdi,[rsp+0x8]
  10:	48 8d 54 24 04       	lea    rdx,[rsp+0x4]
  15:	48 8d 4c 24 03       	lea    rcx,[rsp+0x3]
  1a:	48 89 c6             	mov    rsi,rax
  1d:	e8 00 00 00 00       	call   22 <append_peak+0x22>	1e: R_X86_64_PLT32	_ZN6webcpp9intrusive6detail10carry_leafITkNS0_19appendable_frontierENS0_14basic_frontierIjNS0_18external_reductionIjEEmEEjTkNS0_14ordered_parentINSt12remove_cvrefIDTclsr15frontier_accessINS8_IT_E4typeEEE6accessclsr3stdE7declvalIRKSB_EEEEE4type10value_typeEEER7combineQsr3stdE31is_nothrow_move_constructible_vISH_EEEN5boost6system6resultIvNSL_10error_codeEEERS9_OT0_OT1_-0x4
  22:	80 7c 24 20 01       	cmp    BYTE PTR [rsp+0x20],0x1
  27:	0f 94 c0             	sete   al
  2a:	48 83 c4 28          	add    rsp,0x28
  2e:	c3                   	ret
