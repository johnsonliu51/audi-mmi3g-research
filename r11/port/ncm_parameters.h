/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MMI_NCM_PARAMETERS_H
#define MMI_NCM_PARAMETERS_H
#include <stdint.h>
struct ncm_parameters {
    uint32_t rx_max, tx_max;
    unsigned formats, divisor, remainder, alignment;
};
static unsigned ncm_u16(const unsigned char *p)
{ return (unsigned)p[0] | ((unsigned)p[1] << 8); }
static uint32_t ncm_u32(const unsigned char *p)
{ return ncm_u16(p) | ((uint32_t)ncm_u16(p+2) << 16); }
static int ncm_parse_parameters(struct ncm_parameters *ntb, const unsigned char *p, unsigned length)
{
    if (length < 28 || ncm_u16(p) < 28 || ncm_u16(p) > length) return -1;
    ntb->formats = ncm_u16(p+2);
    ntb->rx_max = ncm_u32(p+4);
    ntb->tx_max = ncm_u32(p+16);
    ntb->divisor = ncm_u16(p+20);
    ntb->remainder = ncm_u16(p+22);
    ntb->alignment = ncm_u16(p+24);
    if (!(ntb->formats & 1) || ntb->rx_max < 2048 || ntb->tx_max < 2048 ||
        !ntb->divisor || (ntb->divisor & (ntb->divisor-1)) ||
        ntb->remainder >= ntb->divisor || ntb->alignment < 4 ||
        (ntb->alignment & (ntb->alignment-1))) return -1;
    if (ntb->rx_max > 32768) ntb->rx_max = 32768;
    return 0;
}
#endif
