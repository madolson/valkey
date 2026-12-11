0000000000614370 <zuiNext.lto_priv.0>:
  614370:	cmpq   $0x0,(%rdi)
  614374:	je     6145e0 <zuiNext.lto_priv.0+0x270>
  61437a:	push   %rbp
  61437b:	mov    %rsp,%rbp
  61437e:	push   %r13
  614380:	push   %r12
  614382:	mov    %rsi,%r12
  614385:	push   %rbx
  614386:	mov    %rdi,%rbx
  614389:	sub    $0x28,%rsp
  61438d:	testb  $0x1,(%rsi)
  614390:	jne    614518 <zuiNext.lto_priv.0+0x1a8>
  614396:	xor    %eax,%eax
  614398:	mov    $0xe,%ecx
  61439d:	mov    %r12,%rdi
  6143a0:	rep stos %rax,%es:(%rdi)
  6143a3:	mov    0x8(%rbx),%eax
  6143a6:	cmp    $0x2,%eax
  6143a9:	je     6144a8 <zuiNext.lto_priv.0+0x138>
  6143af:	cmp    $0x3,%eax
  6143b2:	jne    614701 <zuiNext.lto_priv.0+0x391>
  6143b8:	mov    0xc(%rbx),%eax
  6143bb:	cmp    $0xb,%eax
  6143be:	je     614530 <zuiNext.lto_priv.0+0x1c0>
  6143c4:	cmp    $0x7,%eax
  6143c7:	jne    614717 <zuiNext.lto_priv.0+0x3a7>
  6143cd:	cmpq   $0x0,0x38(%rbx)
  6143d2:	lea    0x20(%rbx),%rdi
  6143d6:	je     6145e8 <zuiNext.lto_priv.0+0x278>
  6143dc:	mov    $0x1,%edx
  6143e1:	mov    $0x1,%ecx
  6143e6:	mov    $0x10,%esi
  6143eb:	call   4ecba0 <fbtreePrefetchAhead>
  6143f0:	mov    0x20(%rbx),%rdx
  6143f4:	test   %rdx,%rdx
  6143f7:	je     614610 <zuiNext.lto_priv.0+0x2a0>
  6143fd:	cmpl   $0x1,0x34(%rbx)
  614401:	je     614610 <zuiNext.lto_priv.0+0x2a0>
  614407:	mov    0x28(%rbx),%rax
  61440b:	test   %rax,%rax
  61440e:	je     6145b0 <zuiNext.lto_priv.0+0x240>
  614414:	movzbl 0x30(%rbx),%edx
  614418:	test   %dl,%dl
  61441a:	jne    61443f <zuiNext.lto_priv.0+0xcf>
  61441c:	mov    0x8(%rax),%rax
  614420:	mov    %rax,0x28(%rbx)
  614424:	test   %rax,%rax
  614427:	je     614588 <zuiNext.lto_priv.0+0x218>
  61442d:	movzbl 0x1(%rax),%edx
  614431:	xor    %ecx,%ecx
  614433:	mov    %dl,%cl
  614435:	mov    %dl,%ch
  614437:	mov    %cx,0x30(%rbx)
  61443b:	test   %dl,%dl
  61443d:	je     61441c <zuiNext.lto_priv.0+0xac>
  61443f:	sub    $0x1,%edx
  614442:	movl   $0x0,0x34(%rbx)
  614449:	mov    %dl,0x30(%rbx)
  61444c:	movzbl %dl,%edx
  61444f:	mov    0x18(%rax,%rdx,8),%r13
  614454:	mov    %r13,0x38(%rbx)
  614458:	test   %r13,%r13
  61445b:	je     61459d <zuiNext.lto_priv.0+0x22d>
  614461:	lea    -0x30(%rbp),%rdx
  614465:	lea    -0x28(%rbp),%rsi
  614469:	mov    %r13,%rdi
  61446c:	call   56d3b0 <orderedIndexItemGetElement>
  614471:	mov    -0x28(%rbp),%rax
  614475:	mov    %r13,%rdi
  614478:	mov    %rax,0x50(%r12)
  61447d:	mov    -0x30(%rbp),%rax
  614481:	mov    %eax,0x58(%r12)
  614486:	call   56da20 <orderedIndexItemGetScore>
  61448b:	mov    $0x1,%eax
  614490:	movsd  %xmm0,0x68(%r12)
  614497:	add    $0x28,%rsp
  61449b:	pop    %rbx
  61449c:	pop    %r12
  61449e:	pop    %r13
  6144a0:	pop    %rbp
  6144a1:	ret
  6144a2:	nopw   0x0(%rax,%rax,1)
  6144a8:	mov    0xc(%rbx),%eax
  6144ab:	cmp    $0x6,%eax
  6144ae:	je     614620 <zuiNext.lto_priv.0+0x2b0>
  6144b4:	cmp    $0x2,%eax
  6144b7:	je     614678 <zuiNext.lto_priv.0+0x308>
  6144bd:	cmp    $0xb,%eax
  6144c0:	jne    61472d <zuiNext.lto_priv.0+0x3bd>
  6144c6:	mov    0x20(%rbx),%rdi
  6144ca:	test   %rdi,%rdi
  6144cd:	je     61459d <zuiNext.lto_priv.0+0x22d>
  6144d3:	lea    0x60(%r12),%rdx
  6144d8:	lea    0x58(%r12),%rsi
  6144dd:	call   51d250 <lpGetValue>
  6144e2:	mov    0x20(%rbx),%rsi
  6144e6:	mov    0x18(%rbx),%rdi
  6144ea:	mov    %rax,0x50(%r12)
  6144ef:	mov    0x17fed2(%rip),%rax        # 7943c8 <__PRETTY_FUNCTION__.8+0x52e48>
  6144f6:	mov    %rax,0x68(%r12)
  6144fb:	call   51ccd0 <lpNext>
  614500:	mov    %rax,0x20(%rbx)
  614504:	add    $0x28,%rsp
  614508:	mov    $0x1,%eax
  61450d:	pop    %rbx
  61450e:	pop    %r12
  614510:	pop    %r13
  614512:	pop    %rbp
  614513:	ret
  614514:	nopl   0x0(%rax)
  614518:	mov    0x48(%rsi),%rdi
  61451c:	call   5a9c20 <sdsfree>
  614521:	jmp    614396 <zuiNext.lto_priv.0+0x26>
  614526:	cs nopw 0x0(%rax,%rax,1)
  614530:	mov    0x20(%rbx),%rdi
  614534:	test   %rdi,%rdi
  614537:	je     61459d <zuiNext.lto_priv.0+0x22d>
  614539:	cmpq   $0x0,0x28(%rbx)
  61453e:	je     61459d <zuiNext.lto_priv.0+0x22d>
  614540:	lea    0x60(%r12),%rdx
  614545:	lea    0x58(%r12),%rsi
  61454a:	call   51d250 <lpGetValue>
  61454f:	mov    0x28(%rbx),%rdi
  614553:	mov    %rax,0x50(%r12)
  614558:	call   60edd0 <zzlGetScore>
  61455d:	mov    0x18(%rbx),%rdi
  614561:	lea    0x28(%rbx),%rdx
  614565:	lea    0x20(%rbx),%rsi
  614569:	movsd  %xmm0,0x68(%r12)
  614570:	call   60f360 <zzlPrev>
  614575:	mov    $0x1,%eax
  61457a:	add    $0x28,%rsp
  61457e:	pop    %rbx
  61457f:	pop    %r12
  614581:	pop    %r13
  614583:	pop    %rbp
  614584:	ret
  614585:	nopl   (%rax)
  614588:	xor    %eax,%eax
  61458a:	movl   $0x1,0x34(%rbx)
  614591:	mov    %ax,0x30(%rbx)
  614595:	movq   $0x0,0x38(%rbx)
  61459d:	xor    %eax,%eax
  61459f:	add    $0x28,%rsp
  6145a3:	pop    %rbx
  6145a4:	pop    %r12
  6145a6:	pop    %r13
  6145a8:	pop    %rbp
  6145a9:	ret
  6145aa:	nopw   0x0(%rax,%rax,1)
  6145b0:	mov    0x10(%rdx),%rax
  6145b4:	mov    %rax,0x28(%rbx)
  6145b8:	test   %rax,%rax
  6145bb:	je     614588 <zuiNext.lto_priv.0+0x218>
  6145bd:	movzbl 0x1(%rax),%edx
  6145c1:	xor    %ecx,%ecx
  6145c3:	movl   $0x0,0x34(%rbx)
  6145ca:	mov    %dl,%cl
  6145cc:	mov    %dl,%ch
  6145ce:	mov    %cx,0x30(%rbx)
  6145d2:	jmp    614418 <zuiNext.lto_priv.0+0xa8>
  6145d7:	nopw   0x0(%rax,%rax,1)
  6145e0:	xor    %eax,%eax
  6145e2:	ret
  6145e3:	nopl   0x0(%rax,%rax,1)
  6145e8:	mov    $0x1,%ecx
  6145ed:	mov    $0x10,%edx
  6145f2:	xor    %esi,%esi
  6145f4:	mov    %rdi,-0x38(%rbp)
  6145f8:	call   4ecba0 <fbtreePrefetchAhead>
  6145fd:	mov    -0x38(%rbp),%rdi
  614601:	jmp    6143dc <zuiNext.lto_priv.0+0x6c>
  614606:	cs nopw 0x0(%rax,%rax,1)
  614610:	movq   $0x0,0x38(%rbx)
  614618:	xor    %eax,%eax
  61461a:	jmp    61459f <zuiNext.lto_priv.0+0x22f>
  61461c:	nopl   0x0(%rax)
  614620:	mov    0x18(%rbx),%rdx
  614624:	mov    0x20(%rbx),%eax
  614627:	cmp    0x4(%rdx),%eax
  61462a:	jae    61459d <zuiNext.lto_priv.0+0x22d>
  614630:	mov    (%rdx),%ecx
  614632:	movslq %eax,%rsi
  614635:	add    $0x8,%rdx
  614639:	cmp    $0x8,%cl
  61463c:	je     6146f8 <zuiNext.lto_priv.0+0x388>
  614642:	cmp    $0x4,%cl
  614645:	je     6146ef <zuiNext.lto_priv.0+0x37f>
  61464b:	movswq (%rdx,%rsi,2),%rdx
  614650:	mov    0x17fd71(%rip),%rsi        # 7943c8 <__PRETTY_FUNCTION__.8+0x52e48>
  614657:	add    $0x1,%eax
  61465a:	mov    %rdx,0x60(%r12)
  61465f:	mov    %rsi,0x68(%r12)
  614664:	mov    %eax,0x20(%rbx)
  614667:	mov    $0x1,%eax
  61466c:	jmp    61457a <zuiNext.lto_priv.0+0x20a>
  614671:	nopl   0x0(%rax)
  614678:	mov    0x18(%rbx),%rdi
  61467c:	lea    -0x28(%rbp),%rsi
  614680:	call   50d380 <hashtableNext>
  614685:	test   %al,%al
  614687:	je     61459d <zuiNext.lto_priv.0+0x22d>
  61468d:	mov    -0x28(%rbp),%rcx
  614691:	mov    %rcx,0x50(%r12)
  614696:	movzbl -0x1(%rcx),%edx
  61469a:	mov    %edx,%eax
  61469c:	and    $0x7,%eax
  61469f:	cmp    $0x4,%al
  6146a1:	ja     457c3c <zuiNext.lto_priv.0.cold>
  6146a7:	movzbl %al,%eax
  6146aa:	jmp    *0x73ca68(,%rax,8)
  6146b1:	mov    -0x9(%rcx),%eax
  6146b4:	mov    %eax,0x58(%r12)
  6146b9:	mov    0x17fd08(%rip),%rax        # 7943c8 <__PRETTY_FUNCTION__.8+0x52e48>
  6146c0:	orl    $0x8,(%r12)
  6146c5:	mov    %rax,0x68(%r12)
  6146ca:	mov    $0x1,%eax
  6146cf:	jmp    61457a <zuiNext.lto_priv.0+0x20a>
  6146d4:	movzwl -0x5(%rcx),%eax
  6146d8:	jmp    6146b4 <zuiNext.lto_priv.0+0x344>
  6146da:	movzbl -0x3(%rcx),%eax
  6146de:	jmp    6146b4 <zuiNext.lto_priv.0+0x344>
  6146e0:	mov    %edx,%eax
  6146e2:	shr    $0x3,%al
  6146e5:	movzbl %al,%eax
  6146e8:	jmp    6146b4 <zuiNext.lto_priv.0+0x344>
  6146ea:	mov    -0x11(%rcx),%eax
  6146ed:	jmp    6146b4 <zuiNext.lto_priv.0+0x344>
  6146ef:	movslq (%rdx,%rsi,4),%rdx
  6146f3:	jmp    614650 <zuiNext.lto_priv.0+0x2e0>
  6146f8:	mov    (%rdx,%rsi,8),%rdx
  6146fc:	jmp    614650 <zuiNext.lto_priv.0+0x2e0>
  614701:	mov    $0x7528d6,%edx
  614706:	mov    $0x6d5,%esi
  61470b:	mov    $0x75289d,%edi
  614710:	xor    %eax,%eax
  614712:	call   4e6390 <_serverPanic>
  614717:	mov    $0x74b682,%edx
  61471c:	mov    $0x6d2,%esi
  614721:	mov    $0x75289d,%edi
  614726:	xor    %eax,%eax
  614728:	call   4e6390 <_serverPanic>
  61472d:	mov    $0x74c355,%edx
  614732:	mov    $0x6b8,%esi
  614737:	mov    $0x75289d,%edi
  61473c:	xor    %eax,%eax
  61473e:	call   4e6390 <_serverPanic>
  614743:	data16 cs nopw 0x0(%rax,%rax,1)
  61474e:	xchg   %ax,%ax

