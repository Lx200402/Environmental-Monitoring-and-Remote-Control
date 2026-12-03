/**
 * @file font_ascii.h
 * ASCII 点阵字库声明（8x16 与 12x24），索引 = 字符 - ' '
 */
#ifndef __FONT_ASCII_H
#define __FONT_ASCII_H

#ifdef __cplusplus
extern "C" {
#endif

extern const unsigned char font16[95][16];   /* 8x16  */
extern const unsigned char font24[95][36];   /* 12x24 */

#ifdef __cplusplus
}
#endif

#endif /* __FONT_ASCII_H */
