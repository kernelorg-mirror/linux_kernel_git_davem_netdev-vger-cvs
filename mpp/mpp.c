  /*
   * Copyright 1996 The Australian National University.
   * Copyright 1996 Fujitsu Laboratories Limited
   * 
   * This software may be distributed under the terms of the Gnu
   * Public License version 2 or later
  */
/*
 *  linux/mpp/mpp.c
 *
 *  Copyright (C) 1996 Robert Cohen
 *
 *  General mpp initialisation and interface
 */

#include <linux/mpp.h>

void
mpp_init(void)
{
	mpp_hw_init();
}
  
