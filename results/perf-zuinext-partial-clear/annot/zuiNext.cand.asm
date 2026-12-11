00000000006143b0 <zuiNext.lto_priv.0>:
  6143b0:	cmpq   $0x0,(%rdi)
  6143b4:	je     614640 <zuiNext.lto_priv.0+0x290>
  6143ba:	push   %rbp
  6143bb:	mov    %rsp,%rbp
  6143be:	push   %r13
  6143c0:	push   %r12
  6143c2:	mov    %rsi,%r12
  6143c5:	push   %rbx
  6143c6:	mov    %rdi,%rbx
  6143c9:	sub    $0x28,%rsp
  6143cd:	testb  $0x1,(%rsi)
  6143d0:	jne    614578 <zuiNext.lto_priv.0+0x1c8>
  6143d6:	mov    0x8(%rbx),%eax
  6143d9:	pxor   %xmm0,%xmm0
  6143dd:	movl   $0x0,(%r12)
  6143e5:	movl   $0x0,0x58(%r12)
  6143ee:	movq   $0x0,0x60(%r12)
  6143f7:	movq   $0x0,0x68(%r12)
  614400:	movups %xmm0,0x48(%r12)
  614406:	cmp    $0x2,%eax
  614409:	je     614508 <zuiNext.lto_priv.0+0x158>
  61440f:	cmp    $0x3,%eax
  614412:	jne    614761 <zuiNext.lto_priv.0+0x3b1>
  614418:	mov    0xc(%rbx),%eax
  61441b:	cmp    $0xb,%eax
  61441e:	je     614590 <zuiNext.lto_priv.0+0x1e0>
  614424:	cmp    $0x7,%eax
  614427:	jne    614777 <zuiNext.lto_priv.0+0x3c7>
  61442d:	cmpq   $0x0,0x38(%rbx)
  614432:	lea    0x20(%rbx),%rdi
  614436:	je     614648 <zuiNext.lto_priv.0+0x298>
  61443c:	mov    $0x1,%edx
  614441:	mov    $0x1,%ecx
  614446:	mov    $0x10,%esi
  61444b:	call   4ecbb0 <fbtreePrefetchAhead>
  614450:	mov    0x20(%rbx),%rdx
  614454:	test   %rdx,%rdx
  614457:	je     614670 <zuiNext.lto_priv.0+0x2c0>
  61445d:	cmpl   $0x1,0x34(%rbx)
  614461:	je     614670 <zuiNext.lto_priv.0+0x2c0>
  614467:	mov    0x28(%rbx),%rax
  61446b:	test   %rax,%rax
  61446e:	je     614610 <zuiNext.lto_priv.0+0x260>
  614474:	movzbl 0x30(%rbx),%edx
  614478:	test   %dl,%dl
  61447a:	jne    61449f <zuiNext.lto_priv.0+0xef>
  61447c:	mov    0x8(%rax),%rax
  614480:	mov    %rax,0x28(%rbx)
  614484:	test   %rax,%rax
  614487:	je     6145e8 <zuiNext.lto_priv.0+0x238>
  61448d:	movzbl 0x1(%rax),%edx
  614491:	xor    %ecx,%ecx
  614493:	mov    %dl,%cl
  614495:	mov    %dl,%ch
  614497:	mov    %cx,0x30(%rbx)
  61449b:	test   %dl,%dl
  61449d:	je     61447c <zuiNext.lto_priv.0+0xcc>
  61449f:	sub    $0x1,%edx
  6144a2:	movl   $0x0,0x34(%rbx)
  6144a9:	mov    %dl,0x30(%rbx)
  6144ac:	movzbl %dl,%edx
  6144af:	mov    0x18(%rax,%rdx,8),%r13
  6144b4:	mov    %r13,0x38(%rbx)
  6144b8:	test   %r13,%r13
  6144bb:	je     6145fd <zuiNext.lto_priv.0+0x24d>
  6144c1:	lea    -0x30(%rbp),%rdx
  6144c5:	lea    -0x28(%rbp),%rsi
  6144c9:	mov    %r13,%rdi
  6144cc:	call   56d3d0 <orderedIndexItemGetElement>
  6144d1:	mov    -0x28(%rbp),%rax
  6144d5:	mov    %r13,%rdi
  6144d8:	mov    %rax,0x50(%r12)
  6144dd:	mov    -0x30(%rbp),%rax
  6144e1:	mov    %eax,0x58(%r12)
  6144e6:	call   56da40 <orderedIndexItemGetScore>
  6144eb:	mov    $0x1,%eax
  6144f0:	movsd  %xmm0,0x68(%r12)
  6144f7:	add    $0x28,%rsp
  6144fb:	pop    %rbx
  6144fc:	pop    %r12
  6144fe:	pop    %r13
  614500:	pop    %rbp
  614501:	ret
  614502:	nopw   0x0(%rax,%rax,1)
  614508:	mov    0xc(%rbx),%eax
  61450b:	cmp    $0x6,%eax
  61450e:	je     614680 <zuiNext.lto_priv.0+0x2d0>
  614514:	cmp    $0x2,%eax
  614517:	je     6146d8 <zuiNext.lto_priv.0+0x328>
  61451d:	cmp    $0xb,%eax
  614520:	jne    61478d <zuiNext.lto_priv.0+0x3dd>
  614526:	mov    0x20(%rbx),%rdi
  61452a:	test   %rdi,%rdi
  61452d:	je     6145fd <zuiNext.lto_priv.0+0x24d>
  614533:	lea    0x60(%r12),%rdx
  614538:	lea    0x58(%r12),%rsi
  61453d:	call   51d270 <lpGetValue>
  614542:	mov    0x20(%rbx),%rsi
  614546:	mov    0x18(%rbx),%rdi
  61454a:	mov    %rax,0x50(%r12)
  61454f:	mov    0x17fe72(%rip),%rax        # 7943c8 <__PRETTY_FUNCTION__.8+0x52e48>
  614556:	mov    %rax,0x68(%r12)
  61455b:	call   51ccf0 <lpNext>
  614560:	mov    %rax,0x20(%rbx)
  614564:	add    $0x28,%rsp
  614568:	mov    $0x1,%eax
  61456d:	pop    %rbx
  61456e:	pop    %r12
  614570:	pop    %r13
  614572:	pop    %rbp
  614573:	ret
  614574:	nopl   0x0(%rax)
  614578:	mov    0x48(%rsi),%rdi
  61457c:	call   5a9c60 <sdsfree>
  614581:	jmp    6143d6 <zuiNext.lto_priv.0+0x26>
  614586:	cs nopw 0x0(%rax,%rax,1)
  614590:	mov    0x20(%rbx),%rdi
  614594:	test   %rdi,%rdi
  614597:	je     6145fd <zuiNext.lto_priv.0+0x24d>
  614599:	cmpq   $0x0,0x28(%rbx)
  61459e:	je     6145fd <zuiNext.lto_priv.0+0x24d>
  6145a0:	lea    0x60(%r12),%rdx
  6145a5:	lea    0x58(%r12),%rsi
  6145aa:	call   51d270 <lpGetValue>
  6145af:	mov    0x28(%rbx),%rdi
  6145b3:	mov    %rax,0x50(%r12)
  6145b8:	call   60ee10 <zzlGetScore>
  6145bd:	mov    0x18(%rbx),%rdi
  6145c1:	lea    0x28(%rbx),%rdx
  6145c5:	lea    0x20(%rbx),%rsi
  6145c9:	movsd  %xmm0,0x68(%r12)
  6145d0:	call   60f3a0 <zzlPrev>
  6145d5:	mov    $0x1,%eax
  6145da:	add    $0x28,%rsp
  6145de:	pop    %rbx
  6145df:	pop    %r12
  6145e1:	pop    %r13
  6145e3:	pop    %rbp
  6145e4:	ret
  6145e5:	nopl   (%rax)
  6145e8:	xor    %eax,%eax
  6145ea:	movl   $0x1,0x34(%rbx)
  6145f1:	mov    %ax,0x30(%rbx)
  6145f5:	movq   $0x0,0x38(%rbx)
  6145fd:	xor    %eax,%eax
  6145ff:	add    $0x28,%rsp
  614603:	pop    %rbx
  614604:	pop    %r12
  614606:	pop    %r13
  614608:	pop    %rbp
  614609:	ret
  61460a:	nopw   0x0(%rax,%rax,1)
  614610:	mov    0x10(%rdx),%rax
  614614:	mov    %rax,0x28(%rbx)
  614618:	test   %rax,%rax
  61461b:	je     6145e8 <zuiNext.lto_priv.0+0x238>
  61461d:	movzbl 0x1(%rax),%edx
  614621:	xor    %ecx,%ecx
  614623:	movl   $0x0,0x34(%rbx)
  61462a:	mov    %dl,%cl
  61462c:	mov    %dl,%ch
  61462e:	mov    %cx,0x30(%rbx)
  614632:	jmp    614478 <zuiNext.lto_priv.0+0xc8>
  614637:	nopw   0x0(%rax,%rax,1)
  614640:	xor    %eax,%eax
  614642:	ret
  614643:	nopl   0x0(%rax,%rax,1)
  614648:	mov    $0x1,%ecx
  61464d:	mov    $0x10,%edx
  614652:	xor    %esi,%esi
  614654:	mov    %rdi,-0x38(%rbp)
  614658:	call   4ecbb0 <fbtreePrefetchAhead>
  61465d:	mov    -0x38(%rbp),%rdi
  614661:	jmp    61443c <zuiNext.lto_priv.0+0x8c>
  614666:	cs nopw 0x0(%rax,%rax,1)
  614670:	movq   $0x0,0x38(%rbx)
  614678:	xor    %eax,%eax
  61467a:	jmp    6145ff <zuiNext.lto_priv.0+0x24f>
  61467c:	nopl   0x0(%rax)
  614680:	mov    0x18(%rbx),%rdx
  614684:	mov    0x20(%rbx),%eax
  614687:	cmp    0x4(%rdx),%eax
  61468a:	jae    6145fd <zuiNext.lto_priv.0+0x24d>
  614690:	mov    (%rdx),%ecx
  614692:	movslq %eax,%rsi
  614695:	add    $0x8,%rdx
  614699:	cmp    $0x8,%cl
  61469c:	je     614758 <zuiNext.lto_priv.0+0x3a8>
  6146a2:	cmp    $0x4,%cl
  6146a5:	je     61474f <zuiNext.lto_priv.0+0x39f>
  6146ab:	movswq (%rdx,%rsi,2),%rdx
  6146b0:	mov    0x17fd11(%rip),%rsi        # 7943c8 <__PRETTY_FUNCTION__.8+0x52e48>
  6146b7:	add    $0x1,%eax
  6146ba:	mov    %rdx,0x60(%r12)
  6146bf:	mov    %rsi,0x68(%r12)
  6146c4:	mov    %eax,0x20(%rbx)
  6146c7:	mov    $0x1,%eax
  6146cc:	jmp    6145da <zuiNext.lto_priv.0+0x22a>
  6146d1:	nopl   0x0(%rax)
  6146d8:	mov    0x18(%rbx),%rdi
  6146dc:	lea    -0x28(%rbp),%rsi
  6146e0:	call   50d3a0 <hashtableNext>
  6146e5:	test   %al,%al
  6146e7:	je     6145fd <zuiNext.lto_priv.0+0x24d>
  6146ed:	mov    -0x28(%rbp),%rcx
  6146f1:	mov    %rcx,0x50(%r12)
  6146f6:	movzbl -0x1(%rcx),%edx
  6146fa:	mov    %edx,%eax
  6146fc:	and    $0x7,%eax
  6146ff:	cmp    $0x4,%al
  614701:	ja     457c3b <zuiNext.lto_priv.0.cold>
  614707:	movzbl %al,%eax
  61470a:	jmp    *0x73ca68(,%rax,8)
  614711:	mov    -0x9(%rcx),%eax
  614714:	mov    %eax,0x58(%r12)
  614719:	mov    0x17fca8(%rip),%rax        # 7943c8 <__PRETTY_FUNCTION__.8+0x52e48>
  614720:	orl    $0x8,(%r12)
  614725:	mov    %rax,0x68(%r12)
  61472a:	mov    $0x1,%eax
  61472f:	jmp    6145da <zuiNext.lto_priv.0+0x22a>
  614734:	movzwl -0x5(%rcx),%eax
  614738:	jmp    614714 <zuiNext.lto_priv.0+0x364>
  61473a:	movzbl -0x3(%rcx),%eax
  61473e:	jmp    614714 <zuiNext.lto_priv.0+0x364>
  614740:	mov    %edx,%eax
  614742:	shr    $0x3,%al
  614745:	movzbl %al,%eax
  614748:	jmp    614714 <zuiNext.lto_priv.0+0x364>
  61474a:	mov    -0x11(%rcx),%eax
  61474d:	jmp    614714 <zuiNext.lto_priv.0+0x364>
  61474f:	movslq (%rdx,%rsi,4),%rdx
  614753:	jmp    6146b0 <zuiNext.lto_priv.0+0x300>
  614758:	mov    (%rdx,%rsi,8),%rdx
  61475c:	jmp    6146b0 <zuiNext.lto_priv.0+0x300>
  614761:	mov    $0x7528d6,%edx
  614766:	mov    $0x6db,%esi
  61476b:	mov    $0x75289d,%edi
  614770:	xor    %eax,%eax
  614772:	call   4e63a0 <_serverPanic>
  614777:	mov    $0x74b682,%edx
  61477c:	mov    $0x6d8,%esi
  614781:	mov    $0x75289d,%edi
  614786:	xor    %eax,%eax
  614788:	call   4e63a0 <_serverPanic>
  61478d:	mov    $0x74c355,%edx
  614792:	mov    $0x6be,%esi
  614797:	mov    $0x75289d,%edi
  61479c:	xor    %eax,%eax
  61479e:	call   4e63a0 <_serverPanic>
  6147a3:	data16 cs nopw 0x0(%rax,%rax,1)
  6147ae:	xchg   %ax,%ax

