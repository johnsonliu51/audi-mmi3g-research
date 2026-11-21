/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CP_LMGR_QUERY_H
#define CP_LMGR_QUERY_H
/* Fixed K0742 image CRC/size gate, one read-only version query. No displayable
 * allocation, layers, surfaces, framebuffer IDs or input ownership changes. */
int cp_lmgr_query(void);
#endif
