#if defined (__svr4__) || defined (__ELF__)

	.section	".text.init",#alloc,#execinstr
	.globl	text_init_begin
text_init_begin:
	.section	".data.init",#alloc,#write
	.globl	data_init_begin
data_init_begin:
#endif
