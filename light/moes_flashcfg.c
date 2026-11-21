/********************************************************************************************************
 * @file    moes_flashcfg.c
 *
 * @brief   See moes_flashcfg.h.
 *
 * @date    2026
 *******************************************************************************************************/

#if (__PROJECT_TL_DIMMABLE_LIGHT__)

#include "../common/comm_cfg.h"
#include "tl_common.h"
#include "drivers/drv_flash.h"
#include "zb_api.h"
#include "zcl_include.h"
#include "factory_reset.h"
#include "moes_eui.h"
#include "moes_flashcfg.h"
#include "moes_nvitems.h"

STATIC_ASSERT(MOES_FLASH_EUI_ASCII_LEN == MOES_EUI_ASCII_LEN);

moes_cfg_t g_moesCfg;
u8 g_ztuCfgDiag[1 + ZTU_CFG_DIAG_LEN];

/* ------------------------------------------------------------------ */
/* Tuya JSON selector -> TLSR8258 GPIO/PWM. These selector values are not
 * physical ZT3L module pad numbers; see light_ts0505b.h for the actual pad
 * mapping. The normal build currently uses compiled GPIO fallbacks. */
static const moes_pinmap_t moes_pinTable[] = {
	{ 4,  GPIO_PB4, 4, AS_PWM4 },
	{ 5,  GPIO_PB5, 5, AS_PWM5 },
	{10,  GPIO_PC2, 0, AS_PWM0 },
	{11,  GPIO_PC3, 1, AS_PWM1 },
	{13,  GPIO_PD2, 3, AS_PWM3 },
};

bool moes_pinmapLookup(u8 jsonPin, moes_pinmap_t *out){
	for(u8 i = 0; i < sizeof(moes_pinTable)/sizeof(moes_pinTable[0]); i++){
		if(moes_pinTable[i].pin == jsonPin){
			*out = moes_pinTable[i];
			return TRUE;
		}
	}
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* Tuya board JSON (ZTU boards). Bitwise CRC-32, reflected 0xEDB88320, the
 * zlib/IEEE one; ~400 bytes once at boot, so no table. */
u32 ztu_crc32(u32 crc, const u8 *p, u32 len){
	crc = ~crc;
	while(len--){
		crc ^= *p++;
		for(u8 k = 0; k < 8; k++){
			crc = (crc >> 1) ^ (0xEDB88320 & (0 - (crc & 1)));
		}
	}
	return ~crc;
}

static bool ztu_keyIs(const char *k, u32 klen, const char *name){
	u32 i = 0;
	for(; i < klen && name[i]; i++){
		if(k[i] != name[i]) return FALSE;
	}
	return (i == klen && name[i] == 0);
}

/* Unsigned decimal; FALSE on empty, non-digit or overflow past 65535. */
static bool ztu_parseU16(const char *v, u32 vlen, u16 *out){
	u32 n = 0;
	if(vlen == 0 || vlen > 5) return FALSE;
	for(u32 i = 0; i < vlen; i++){
		if(v[i] < '0' || v[i] > '9') return FALSE;
		n = n * 10 + (u32)(v[i] - '0');
	}
	if(n > 0xFFFF) return FALSE;
	*out = (u16)n;
	return TRUE;
}

/* Parse "{k:v,k:v,...}" (Tuya's unquoted form). Only the keys the light
 * needs are taken; unknown keys are skipped. Channel pins left 0xFF are
 * absent on this board. The result is valid only if cmod names a known
 * channel set and every channel it names has a pin the selector table
 * knows, with no pin used twice. */
bool ztu_cfgParseJson(const char *js, u32 len, moes_cfg_t *out){
	u8 *pins[5] = { &out->pin_r, &out->pin_g, &out->pin_b, &out->pin_c, &out->pin_w };
	u8 *lvs[5]  = { &out->lv_r,  &out->lv_g,  &out->lv_b,  &out->lv_c,  &out->lv_w };
	static const char *pinKeys[5] = { "r_pin", "g_pin", "b_pin", "c_pin", "w_pin" };
	static const char *lvKeys[5]  = { "r_lv",  "g_lv",  "b_lv",  "c_lv",  "w_lv" };
	bool cmodSeen = FALSE;
	bool want[5] = { FALSE, FALSE, FALSE, FALSE, FALSE };

	for(u8 i = 0; i < 5; i++){ *pins[i] = 0xFF; *lvs[i] = 1; }
	out->pwmhz = 0;

	if(len < 2 || js[0] != '{' || js[len - 1] != '}') return FALSE;

	u32 i = 1;
	while(i < len - 1){
		u32 k = i;
		while(i < len - 1 && js[i] != ':' && js[i] != ',') i++;
		if(i >= len - 1 || js[i] != ':'){
			/* bare token or trailing comma: skip it */
			i++;
			continue;
		}
		u32 klen = i - k;
		u32 v = ++i;
		while(i < len - 1 && js[i] != ',') i++;
		u32 vlen = i - v;
		i++;   /* past ',' */

		const char *key = js + k;
		const char *val = js + v;
		u16 n;

		for(u8 c = 0; c < 5; c++){
			if(ztu_keyIs(key, klen, pinKeys[c])){
				if(!ztu_parseU16(val, vlen, &n) || n > 0xFE) return FALSE;
				*pins[c] = (u8)n;
			}else if(ztu_keyIs(key, klen, lvKeys[c])){
				if(!ztu_parseU16(val, vlen, &n) || n > 1) return FALSE;
				*lvs[c] = (u8)n;
			}
		}
		if(ztu_keyIs(key, klen, "pwmhz")){
			if(ztu_parseU16(val, vlen, &n)) out->pwmhz = n;
		}else if(ztu_keyIs(key, klen, "cmod")){
			cmodSeen = TRUE;
			/* rgbcw, rgbc, rgb, cw, c ... (Tuya channel-mode string) */
			for(u32 j = 0; j < vlen; j++){
				const char *set = "rgbcw";
				u8 c = 0;
				while(c < 5 && set[c] != val[j]) c++;
				if(c == 5) return FALSE;
				want[c] = TRUE;
			}
		}
	}

	if(!cmodSeen) return FALSE;

	moes_pinmap_t map;
	u8 any = 0;
	for(u8 c = 0; c < 5; c++){
		if(!want[c]){
			*pins[c] = 0xFF;   /* not in cmod: not fitted, leave the pad alone */
			continue;
		}
		if(*pins[c] == 0xFF || !moes_pinmapLookup(*pins[c], &map)) return FALSE;
		for(u8 d = 0; d < c; d++){
			if(*pins[d] == *pins[c]) return FALSE;
		}
		any++;
	}
	if(!any) return FALSE;

	out->rgb = (want[0] || want[1] || want[2]) ? 1 : 0;
	return TRUE;
}

#if defined(ZTU_BOARD_JSON) && !defined(ZTU_HOSTTEST)
static bool ztu_flashCfgLoadJson(void){
	u8 hdr[ZTU_BOARD_JSON_HDR_LEN];
	static char js[ZTU_BOARD_JSON_MAX_LEN];

	flash_read(MOES_FLASH_CFG_ADDR, ZTU_BOARD_JSON_HDR_LEN, hdr);
	u32 magic = hdr[0] | (hdr[1] << 8) | (hdr[2] << 16) | ((u32)hdr[3] << 24);
	u32 crc   = hdr[4] | (hdr[5] << 8) | (hdr[6] << 16) | ((u32)hdr[7] << 24);
	u32 len   = hdr[8] | (hdr[9] << 8);
	if(magic != ZTU_BOARD_JSON_MAGIC || len < 2 || len > ZTU_BOARD_JSON_MAX_LEN){
		return FALSE;
	}
	flash_read(MOES_FLASH_CFG_ADDR + ZTU_BOARD_JSON_HDR_LEN, len, (u8 *)js);
	if(ztu_crc32(0, (u8 *)js, len) != crc){
		return FALSE;
	}
	return ztu_cfgParseJson(js, len, &g_moesCfg);
}
#endif

/* ------------------------------------------------------------------ */
void moes_flashCfgLoad(void){
	memset((u8 *)&g_moesCfg, 0, sizeof(g_moesCfg));

	/* Compiled-in board constants (device_config/light_ts0505b.h). These were
	 * read out of the factory JSON at 0x0F8000 on a real unit and independently
	 * confirmed against doctor64's traced schematic for the same ZT3L board,
	 * so they are known-good for every unit in this fleet.
	 *
	 * NOTE: parsing that JSON at runtime is deliberately NOT done. The whole
	 * fleet is one hardware revision, so it buys nothing, and the parser is a
	 * boot-path failure mode: a bad parse yields nonsense pin numbers or a
	 * nonsense PWM period on a device that cannot be recovered without wires.
	 * moes_flashGetIeee() below still reads the per-device identity block,
	 * which is the one value that genuinely differs per unit. */
	g_moesCfg.pwmhz     = MOES_PWM_FREQUENCY_DEFAULT;
	g_moesCfg.rstnum    = FACTORY_RESET_POWER_CNT_THRESHOLD;
	g_moesCfg.pmemory   = 1;
	g_moesCfg.defbright = 100;
	g_moesCfg.deftemp   = 100;
	g_moesCfg.gmwr = 100; g_moesCfg.gmwg = 100; g_moesCfg.gmwb = 100;

	/* pin_* left 0 on purpose: moes_chanInit() then takes the compiled
	 * GPIO/PWM-channel path rather than a module-pin lookup. */
	g_moesCfg.valid = 0;

#if defined(ZTU_BOARD_JSON)
	/* ZTU strip controllers (C02Z/C05Z family) differ in which channels are
	 * fitted and where, and the units in the field can't be opened to check.
	 * The JSON carries a CRC-32, so a torn or foreign block is rejected and
	 * the compiled map above stays in force; a block that passes is the one
	 * stock booted from. */
	moes_cfg_t saved = g_moesCfg;
	if(ztu_flashCfgLoadJson()){
		/* The 8258's PWM counter is 16 bits at 48 MHz: below ~733 Hz the
		 * period overflows. Stock's 500 Hz is out of reach, so keep the
		 * compiled default unless the JSON asks for something in range. */
		if(g_moesCfg.pwmhz < 1000 || g_moesCfg.pwmhz > 20000){
			g_moesCfg.pwmhz = saved.pwmhz;
		}
		g_moesCfg.valid = 1;
	}else{
		g_moesCfg = saved;
	}
#endif

	g_ztuCfgDiag[0] = ZTU_CFG_DIAG_LEN;
	g_ztuCfgDiag[1] = g_moesCfg.valid;
	g_ztuCfgDiag[2] = g_moesCfg.rgb;
	g_ztuCfgDiag[3] = g_moesCfg.valid ? g_moesCfg.pin_r : 0xFF;
	g_ztuCfgDiag[4] = g_moesCfg.valid ? g_moesCfg.pin_g : 0xFF;
	g_ztuCfgDiag[5] = g_moesCfg.valid ? g_moesCfg.pin_b : 0xFF;
	g_ztuCfgDiag[6] = g_moesCfg.valid ? g_moesCfg.pin_c : 0xFF;
	g_ztuCfgDiag[7] = g_moesCfg.valid ? g_moesCfg.pin_w : 0xFF;
	g_ztuCfgDiag[8] = (g_moesCfg.lv_r ? 1 : 0) | (g_moesCfg.lv_g ? 2 : 0) | (g_moesCfg.lv_b ? 4 : 0)
					| (g_moesCfg.lv_c ? 8 : 0) | (g_moesCfg.lv_w ? 16 : 0);
}

/* ------------------------------------------------------------------ */
bool moes_flashGetIeee(u8 *ieee){
	u8 ascii[MOES_FLASH_EUI_ASCII_LEN];

	flash_read(MOES_FLASH_TUYA_ID_ADDR + MOES_FLASH_EUI_ASCII_OFF,
			   MOES_FLASH_EUI_ASCII_LEN, ascii);

	return moes_euiParseDisplayAscii(ascii, ieee);
}

/* ------------------------------------------------------------------ */
/* Reset-counter skip flag: one byte in our own NV module so the swap and
 * bank-migration soft resets are never mistaken for user power cycles.
 * (nv item ids are per-module; APP module id 6, we take a private id.) */

void moes_resetSkipNextBoot(void){
	u8 one = 1;
	nv_flashWriteNew(1, NV_MODULE_APP, MOES_NV_ITEM_SKIP_RST, 1, &one);
}

bool moes_resetConsumeSkipFlag(void){
	u8 flag = 0;
	if(moes_nvReadByteExact(MOES_NV_ITEM_SKIP_RST, &flag) == NV_SUCC && flag){
		flag = 0;
		nv_flashWriteNew(1, NV_MODULE_APP, MOES_NV_ITEM_SKIP_RST, 1, &flag);
		return TRUE;
	}
	return FALSE;
}

#endif  /* __PROJECT_TL_DIMMABLE_LIGHT__ */
