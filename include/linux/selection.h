/*
 * selection.h
 *
 * Interface between console.c, tty_io.c, vt.c, vc_screen.c and selection.c
 */

#include <linux/config.h>

extern int sel_cons;

extern void clear_selection(void);
extern int set_selection(const unsigned long arg, struct tty_struct *tty, int user);
extern int paste_selection(struct tty_struct *tty);
extern int sel_loadlut(const unsigned long arg);
extern int mouse_reporting(void);
extern void mouse_report(struct tty_struct * tty, int butt, int mrx, int mry);

#ifdef CONFIG_ABSTRACT_CONSOLE
#define video_num_columns	(vc_cons[currcons].d->vc_cols)
#define video_num_lines		(vc_cons[currcons].d->vc_rows)
#define video_size_row		(vc_cons[currcons].d->vc_size_row)
#define video_screen_size	(vc_cons[currcons].d->vc_screenbuf_size)
#define can_do_color		(vc_cons[currcons].d->vc_can_do_color)
#else /* !CONFIG_ABSTRACT_CONSOLE */
extern unsigned long video_num_columns;
extern unsigned long video_num_lines;
extern unsigned long video_size_row;
extern unsigned char video_type;
extern unsigned long video_mem_base;
extern unsigned long video_mem_term;
extern unsigned long video_screen_size;
extern unsigned short video_port_reg;
extern unsigned short video_port_val;
extern int can_do_color;
#endif /* !CONFIG_ABSTRACT_CONSOLE */

extern int console_blanked;

extern unsigned long video_font_height;
extern unsigned long video_scan_lines;
extern unsigned long default_font_height;
extern int video_font_is_default;

extern unsigned char color_table[];
extern int default_red[];
extern int default_grn[];
extern int default_blu[];

extern unsigned short __real_origin;
extern unsigned short __origin;
extern unsigned char has_wrapped;

extern unsigned short *vc_scrbuf[MAX_NR_CONSOLES];

extern void do_unblank_screen(void);
extern unsigned short *screen_pos(int currcons, int w_offset, int viewed);
extern unsigned short screen_word(int currcons, int offset, int viewed);
extern int scrw2glyph(unsigned short scr_word);
extern void complement_pos(int currcons, int offset);
extern void invert_screen(int currcons, int offset, int count, int shift);

#define reverse_video_char(a)	(((a) & 0x88) | ((((a) >> 4) | ((a) << 4)) & 0x77))
#define reverse_video_short(a)	(((a) & 0x88ff) | \
	(((a) & 0x7000) >> 4) | (((a) & 0x0700) << 4))
/* this latter line used to have masks 0xf000 and 0x0f00, but selection
   requires a self-inverse operation; moreover, the old version looks wrong */
#ifdef CONFIG_ABSTRACT_CONSOLE
#define reverse_video_short_mono(a)	((a) ^ 0x800)
#define complement_video_short(a)	((a) ^ (can_do_color ? 0x7700 : 0x800))
#else /* !CONFIG_ABSTRACT_CONSOLE */
#define reverse_video_short_mono(a)	((a) ^ ((((a) & 0x0700) == 0x0100) ? \
						0x7000 : 0x7700))
#define complement_video_short(a)	((a) ^ 0x7700)
#endif /* !CONFIG_ABSTRACT_CONSOLE */

extern void getconsxy(int currcons, char *p);
extern void putconsxy(int currcons, char *p);


/* how to access screen memory */

#include <linux/config.h>

#if defined(CONFIG_TGA_CONSOLE)

extern int tga_blitc(unsigned int, unsigned long);
extern unsigned long video_mem_term;

/*
 * TGA console screen memory access
 * 
 * TGA is *not* a character/attribute cell device; font bitmaps must be rendered
 * to the screen pixels.
 *
 * We must test for an Alpha kernel virtual address that falls within
 *  the "shadow screen" memory. This condition indicates we really want 
 *  to write to the screen, so, we do... :-)
 *
 * NOTE also: there's only *TWO* operations: to put/get a character/attribute.
 *  All the others needed by VGA support go away, as Not Applicable for TGA.
 */
static inline void scr_writew(unsigned short val, unsigned short * addr)
{
        /*
         * always deposit the char/attr, then see if it was to "screen" mem.
	 * if so, then render the char/attr onto the real screen.
         */
        *addr = val;
        if ((unsigned long)addr < video_mem_term &&
	    (unsigned long)addr >= video_mem_base) {
                tga_blitc(val, (unsigned long) addr);
        }
}

static inline unsigned short scr_readw(unsigned short * addr)
{
	return *addr;
}

#elif defined(CONFIG_SUN_CONSOLE)

struct suncons_operations {
	void (*memsetw)(void *, unsigned short, unsigned int);
	void (*memcpyw)(unsigned short *, unsigned short *, unsigned int);
	void (*scr_writew)(unsigned short, unsigned short *);
	unsigned short (*scr_readw)(unsigned short *);
	void (*get_scrmem)(int);
	void (*set_scrmem)(int, long);
	void (*set_origin)(unsigned short);
	void (*hide_cursor)(void);
	void (*set_cursor)(int);
	int (*set_get_font)(char *, int, int);
	int (*con_adjust_height)(unsigned long);
	int (*set_get_cmap)(unsigned char *, int);
	void (*set_palette)(void);
	void (*set_other_palette)(int);
	void (*console_restore_palette)(void);
	unsigned long (*con_type_init)(unsigned long, const char **);
	void (*con_type_init_finish)(void);

	/* VESA powerdown methods */
	void (*vesa_blank)(void);
	void (*vesa_unblank)(void);
	void (*set_vesa_blanking)(const unsigned long);
	void (*vesa_powerdown)(void);

	void (*clear_screen)(void);
	void (*render_screen)(void);
	void (*clear_margin)(void);
};

extern struct suncons_operations suncons_ops;

#define memsetw(s,c,count)	suncons_ops.memsetw((s),(c),(count))
#define memcpyw(to,from,count)	suncons_ops.memcpyw((to),(from),(count))
#define scr_writew(val,addr)	suncons_ops.scr_writew((val),(addr))
#define scr_readw(addr)		suncons_ops.scr_readw((addr))

#elif defined(CONFIG_PMAC_CONSOLE)
extern void pmac_blitc(unsigned, unsigned long);
extern void memsetw(unsigned short *p, unsigned short c, unsigned count);
extern void memcpyw(unsigned short *to, unsigned short *from, unsigned count);

/* like the TGA stuff */
static inline void scr_writew(unsigned short val, unsigned short * addr)
{
        if ((unsigned long)addr < video_mem_term &&
	    (unsigned long)addr >= video_mem_base) {
		if (*addr != val) {
			*addr = val;
			pmac_blitc(val, (unsigned long) addr);
		}
        } else
		*addr = val;
}

static inline unsigned short scr_readw(unsigned short * addr)
{
	return *addr;
}

#elif defined(CONFIG_ABSTRACT_CONSOLE)
static inline void scr_writew(unsigned short val, unsigned short *addr)
{
	/* simply store the value in the "shadow screen" memory */
	*addr = cpu_to_le16(val);
}

static inline unsigned short scr_readw(unsigned short * addr)
{
	return le16_to_cpu(*addr);
}

#elif defined(CONFIG_VGA_CONSOLE)

/*
 * normal VGA console access
 *
 */ 

#include <asm/io.h> 

/*
 * NOTE: "(long) addr < 0" tests for an Alpha kernel virtual address; this
 *  indicates a VC's backing store; otherwise, it's a bus memory address, for
 *  the VGA's screen memory, so we do the Alpha "swizzle"... :-)
 */
static inline void scr_writeb(unsigned char val, unsigned char * addr)
{
	if ((long) addr < 0)
		*addr = val;
	else
		writeb(val, (unsigned long) addr);
}

static inline unsigned char scr_readb(unsigned char * addr)
{
	if ((long) addr < 0)
		return *addr;
	return readb((unsigned long) addr);
}

#ifdef CONFIG_SOFTCURSOR
/*
 * Note: We needn't to patch scr_readb as nobody
 * uses scr_readb/scr_writeb for changing the attributes.
 */
extern unsigned long softcursor_pos;
extern unsigned short softcursor_origval;
extern unsigned short add_softcursor(unsigned short i);
#endif

static inline void scr_writew(unsigned short val, unsigned short * addr)
{
#ifdef CONFIG_SOFTCURSOR
	if ((unsigned long) addr == softcursor_pos)
		val = add_softcursor(val);
#endif
#ifdef __powerpc__
	st_le16(addr, val);
#else
	if ((long) addr < 0)
		*addr = val;
	else
		writew(val, (unsigned long) addr);
#endif /* !__powerpc__ */
}

static inline unsigned short scr_readw(unsigned short * addr)
{
#ifdef CONFIG_SOFTCURSOR
	if ((unsigned long) addr == softcursor_pos)
		return softcursor_origval;
#endif
#ifdef __powerpc__
	return ld_le16(addr);
#else
	if ((long) addr < 0)
		return *addr;
	return readw((unsigned long) addr);
#endif /* !__powerpc__ */	
}
#else
#error "Oh no, where is my console?"
#endif /* CONFIG_TGA_CONSOLE */

#if !(defined(CONFIG_SUN_CONSOLE) || defined(CONFIG_PMAC_CONSOLE))
static inline void memsetw(void * s, unsigned short c, unsigned int count)
{
	unsigned short * addr = (unsigned short *) s;

	count /= 2;
	while (count) {
		count--;
		scr_writew(c, addr++);
	}
}

static inline void memcpyw(unsigned short *to, unsigned short *from,
			   unsigned int count)
{
	count /= 2;
	while (count) {
		count--;
		scr_writew(scr_readw(from++), to++);
	}
}
#endif /* CONFIG_SUN_CONSOLE */
