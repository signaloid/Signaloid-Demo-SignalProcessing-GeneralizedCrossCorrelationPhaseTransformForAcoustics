SOURCES =\
	main.c\
	kernel.c\
	gcc-phat-uxhw.c\
	gcc-phat-monte-carlo.c\
	common.c\
	utilities.c\
	gcc-phat.c\
	pipe-leakLocalization.c\
	synthetic-signals.c\
	kiss_fft.c

# kiss_fft.c must use the same sample type as gcc-phat.c and synthetic-signals.c.
CFLAGS += -Dkiss_fft_scalar=double
