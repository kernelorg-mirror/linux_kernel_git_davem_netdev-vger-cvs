/* $Id: dcr.h,v 1.1 2001-03-01 21:34:49 davem Exp $ */
#ifndef _SPARC64_DCR_H
#define _SPARC64_DCR_H

/* UltraSparc-III Dispatch Control Register, ASR 0x12 */
#define %dcr %asr18

#define DCR_BPE		0x0000000000000020UL /* Branch Predict Enable		*/
#define DCR_RPE		0x0000000000000010UL /* Return Address Prediction Enable*/
#define DCR_SI		0x0000000000000008UL /* Single Instruction Disable	*/
#define DCR_MS		0x0000000000000001UL /* Multi-Scalar dispatch		*/

#endif /* _SPARC64_DCR_H */
