#!/bin/sh
sed -n -e '/check_asm_data:/,/\.size/p' <$1 | sed -e 's/check_asm_data://' -e 's/\.size.*//' -e 's/\.long[ 	]\([0-9]*\)/\1,/' >>$2
