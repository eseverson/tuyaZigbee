/********************************************************************************************************
 * @file    moes_flashcfg.h
 *
 * @brief   Runtime board configuration from the Tuya factory blocks.
 *
 * The stock firmware keeps the board's whole hardware definition as a
 * plaintext (unquoted-key) JSON block at flash 0x0F8000, prefixed by the
 * magic EF FE ED FE, and the device's Zigbee identity as an ASCII EUI-64
 * inside the Tuya factory block at 0x0FB000 ("productId\0"... secret,
 * token, then 16 hex chars starting with the Telink OUI a4:c1:38).
 *
 * Reading these at boot keeps the replacement firmware data-driven the
 * way stock is: pin assignment, active level, PWM frequency, white-balance
 * trim and the factory-reset power-cycle count all come from flash, so a
 * hardware revision with different wiring needs no recompile. Everything
 * has a compiled fallback in device_config/light_ts0505b.h.
 *
 * @date    2026
 *******************************************************************************************************/

#pragma once

#if defined(__cplusplus)
extern "C" {
#endif

/* Tuya factory flash layout (1 MB part) */
#define MOES_FLASH_CFG_ADDR            0x0F8000
#define MOES_FLASH_CFG_MAGIC           {0xEF, 0xFE, 0xED, 0xFE}
#define MOES_FLASH_TUYA_ID_ADDR        0x0FB000
/* MOES (build 17): the ASCII EUI-64 lives at +0xB0, not +0x58. Verified
 * across separate factory blocks. The +0x58 field is a 12-char factory/auth
 * string; reading 16 chars from there either fails on its NUL (fine) or,
 * worse, parses when the following bytes happen to be hex - yielding a
 * wrong but plausible EUI. The correct field has parsed cleanly on every
 * unit examined. */
#define MOES_FLASH_EUI_ASCII_OFF       0xB0
#define MOES_FLASH_EUI_ASCII_LEN       16

typedef struct {
	u8 valid;            /* block parsed OK */
	u16 pwmhz;
	u8  rstnum;
	u8  pmemory;

	/* module pin numbers per channel, 0xFF = unknown */
	u8  pin_r, pin_g, pin_b, pin_c, pin_w;
	u8  lv_r, lv_g, lv_b, lv_c, lv_w;   /* active level, 1 = active high */

	/* white-balance trim, percent */
	u8  gmwr, gmwg, gmwb;

	u8  defbright;       /* percent */
	u8  deftemp;         /* percent */

	u8  rgb;             /* cmod includes rgb (valid only when valid=1) */
} moes_cfg_t;

/* Tuya board JSON header (ZTU/ZT3L strip controllers, e.g. Giderwel C02Z):
 * EF BE AD DE, u32 CRC-32 (zlib) of the JSON text, u16 JSON length, then the
 * unquoted-key JSON itself. */
#define ZTU_BOARD_JSON_MAGIC           0xDEADBEEF
#define ZTU_BOARD_JSON_HDR_LEN         10
#define ZTU_BOARD_JSON_MAX_LEN         1024

/* Host-testable pieces of the loader. */
u32  ztu_crc32(u32 crc, const u8 *p, u32 len);

/* ZCL octet string mirror of the config in use: length byte + 8 bytes, see
 * ZCL_ATTRID_ZTU_DIAG_BOARD_CFG. Filled by moes_flashCfgLoad(). */
#define ZTU_CFG_DIAG_LEN               8
extern u8 g_ztuCfgDiag[1 + ZTU_CFG_DIAG_LEN];
bool ztu_cfgParseJson(const char *js, u32 len, moes_cfg_t *out);

extern moes_cfg_t g_moesCfg;

/* Parse the blocks. Safe to call more than once. */
void moes_flashCfgLoad(void);

/* Tuya JSON selector -> TLSR8258 GPIO + PWM channel. The selector is not a
 * physical ZT3L module pad number. Returns FALSE if it is unknown. */
typedef struct {
	u8  pin;             /* Tuya JSON selector, not a module pad number */
	u32 gpio;            /* GPIO_PB4 ... */
	u8  pwmChannel;      /* silicon-fixed PWM channel for this pin */
	u16 pwmMux;          /* gpio_set_func() mux value */
} moes_pinmap_t;
bool moes_pinmapLookup(u8 jsonPin, moes_pinmap_t *out);

/* Tuya display-order ASCII EUI-64 -> 8 SDK-internal, LSB-first bytes. FALSE
 * if the block is absent or not 16 hex digits, and leaves ieee unchanged on
 * failure. The display-order Telink OUI (a4:c1:38) prefix is asserted. */
bool moes_flashGetIeee(u8 *ieee);

/* The 3-power-cycle reset counter must not count the soft resets the OTA
 * swap and the bank migration perform: set the skip flag before every
 * intentional SYSTEM_RESET(). Persisted in our own NV module. */
void moes_resetSkipNextBoot(void);
bool moes_resetConsumeSkipFlag(void);

#if defined(__cplusplus)
}
#endif
