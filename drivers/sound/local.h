/* Computer generated file. Please don't edit! */

#define KERNEL_COMPATIBLE_CONFIG

#define SELECTED_SOUND_OPTIONS	0x00000000

#if \
  defined(CONFIG_PSS) || defined(CONFIG_SSCAPE) || \
  defined(CONFIG_CS4232) || defined(CONFIG_MAUI)
#	define CONFIG_MPU_EMU
#endif

#if \
  defined(CONFIG_PSS) || defined(CONFIG_GUS16) || \
  defined(CONFIG_GUSMAX) || defined(CONFIG_MSS) || \
  defined(CONFIG_SSCAPE) || defined(CONFIG_TRIX) || \
  defined(CONFIG_MAD16) || defined(CONFIG_CS4232) || \
  defined(CONFIG_OPL3SA1)
#	define CONFIG_AD1848
#endif

#if \
  defined(CONFIG_SB) || defined(CONFIG_TRIX) || \
  defined(CONFIG_MAD16)
#	define CONFIG_SBDSP
#endif

#if \
  defined(CONFIG_SB) || defined(CONFIG_TRIX) || \
  defined(CONFIG_MAD16) || defined(CONFIG_OPL3SA1)
#	define CONFIG_UART401
#endif

#if \
  defined(CONFIG_GUS)
#	define CONFIG_GUSHW
#endif

#if \
  defined(CONFIG_SSCAPE)
#	define CONFIG_SSCAPEHW
#endif

#if \
  defined(CONFIG_PAS) || defined(CONFIG_SB) || \
  defined(CONFIG_ADLIB) || defined(CONFIG_GUS) || \
  defined(CONFIG_MPU401) || defined(CONFIG_PSS) || \
  defined(CONFIG_GUS16) || defined(CONFIG_GUSMAX) || \
  defined(CONFIG_MSS) || defined(CONFIG_SSCAPE) || \
  defined(CONFIG_TRIX) || defined(CONFIG_MAD16) || \
  defined(CONFIG_CS4232) || defined(CONFIG_MAUI) || \
  defined(CONFIG_OPL3SA1) || defined(CONFIG_SOFTOSS) || \
  defined(CONFIG_YM3812_AUTO)
#	define CONFIG_SEQUENCER
#endif

#if \
  defined(CONFIG_PAS) || defined(CONFIG_SB) || \
  defined(CONFIG_GUS) || defined(CONFIG_PSS) || \
  defined(CONFIG_GUS16) || defined(CONFIG_GUSMAX) || \
  defined(CONFIG_MSS) || defined(CONFIG_SSCAPE) || \
  defined(CONFIG_TRIX) || defined(CONFIG_MAD16) || \
  defined(CONFIG_CS4232) || defined(CONFIG_OPL3SA1) || \
  defined(CONFIG_SOFTOSS)
#	define CONFIG_AUDIO
#endif

#if \
  defined(CONFIG_PAS) || defined(CONFIG_SB) || \
  defined(CONFIG_GUS) || defined(CONFIG_MPU401) || \
  defined(CONFIG_PSS) || defined(CONFIG_GUS16) || \
  defined(CONFIG_GUSMAX) || defined(CONFIG_SSCAPE) || \
  defined(CONFIG_TRIX) || defined(CONFIG_MAD16) || \
  defined(CONFIG_CS4232) || defined(CONFIG_MAUI) || \
  defined(CONFIG_OPL3SA1) || defined(CONFIG_SOFTOSS)
#	define CONFIG_MIDI
#endif

#define SOUND_CONFIG_DATE "Sat Oct 11 13:55:38 EEST 1997"
#define SOUND_CONFIG_BY "root"
#define SOUND_UNAME_A "Linux connecting.netppl.fi 2.1.57 #2 Tue Oct 7 01:52:17 EEST 1997 i586 unknown"
/* Computer generated file. Please don't edit! */

#define KERNEL_COMPATIBLE_CONFIG

#define SELECTED_SOUND_OPTIONS	0x00000000

#if \
  defined(CONFIG_PSS) || defined(CONFIG_SSCAPE) || \
  defined(CONFIG_CS4232) || defined(CONFIG_MAUI)
#	define CONFIG_MPU_EMU
#endif

#if \
  defined(CONFIG_PSS) || defined(CONFIG_GUS16) || \
  defined(CONFIG_GUSMAX) || defined(CONFIG_MSS) || \
  defined(CONFIG_SSCAPE) || defined(CONFIG_TRIX) || \
  defined(CONFIG_MAD16) || defined(CONFIG_CS4232) || \
  defined(CONFIG_OPL3SA1)
#	define CONFIG_AD1848
#endif

#if \
  defined(CONFIG_SB) || defined(CONFIG_TRIX) || \
  defined(CONFIG_MAD16)
#	define CONFIG_SBDSP
#endif

#if \
  defined(CONFIG_SB) || defined(CONFIG_TRIX) || \
  defined(CONFIG_MAD16) || defined(CONFIG_OPL3SA1)
#	define CONFIG_UART401
#endif

#if \
  defined(CONFIG_GUS)
#	define CONFIG_GUSHW
#endif

#if \
  defined(CONFIG_SSCAPE)
#	define CONFIG_SSCAPEHW
#endif

#if \
  defined(CONFIG_PAS) || defined(CONFIG_SB) || \
  defined(CONFIG_ADLIB) || defined(CONFIG_GUS) || \
  defined(CONFIG_MPU401) || defined(CONFIG_PSS) || \
  defined(CONFIG_GUS16) || defined(CONFIG_GUSMAX) || \
  defined(CONFIG_MSS) || defined(CONFIG_SSCAPE) || \
  defined(CONFIG_TRIX) || defined(CONFIG_MAD16) || \
  defined(CONFIG_CS4232) || defined(CONFIG_MAUI) || \
  defined(CONFIG_OPL3SA1) || defined(CONFIG_SOFTOSS) || \
  defined(CONFIG_YM3812_AUTO)
#	define CONFIG_SEQUENCER
#endif

#if \
  defined(CONFIG_PAS) || defined(CONFIG_SB) || \
  defined(CONFIG_GUS) || defined(CONFIG_PSS) || \
  defined(CONFIG_GUS16) || defined(CONFIG_GUSMAX) || \
  defined(CONFIG_MSS) || defined(CONFIG_SSCAPE) || \
  defined(CONFIG_TRIX) || defined(CONFIG_MAD16) || \
  defined(CONFIG_CS4232) || defined(CONFIG_OPL3SA1) || \
  defined(CONFIG_SOFTOSS)
#	define CONFIG_AUDIO
#endif

#if \
  defined(CONFIG_PAS) || defined(CONFIG_SB) || \
  defined(CONFIG_GUS) || defined(CONFIG_MPU401) || \
  defined(CONFIG_PSS) || defined(CONFIG_GUS16) || \
  defined(CONFIG_GUSMAX) || defined(CONFIG_SSCAPE) || \
  defined(CONFIG_TRIX) || defined(CONFIG_MAD16) || \
  defined(CONFIG_CS4232) || defined(CONFIG_MAUI) || \
  defined(CONFIG_OPL3SA1) || defined(CONFIG_SOFTOSS)
#	define CONFIG_MIDI
#endif

#define SOUND_CONFIG_DATE "Wed Oct 8 07:23:50 MDT 1997"
#define SOUND_CONFIG_BY "cort"
#define SOUND_UNAME_A "Linux cerebus.cs.nmt.edu 2.1.57 #9 Wed Oct 8 03:55:01 MDT 1997 ppc unknown"
