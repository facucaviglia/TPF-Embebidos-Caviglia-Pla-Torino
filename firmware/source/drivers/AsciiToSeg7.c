/*****************************************************************************
  @file     AsciiToSeg7.c
  @brief    Codificacion de ASCII a 7 segmentos
  @author   jtori & jpla
  @version  3.0 - TPF (uC/OS-III)
 ******************************************************************************/

/*******************************************************************************
 *                                 ENCABEZADOS
 ******************************************************************************/
#include "AsciiToSeg7.h"

/*******************************************************************************
 *                                   MACROS
 ******************************************************************************/
#define FIRST_CHAR  ' '
#define LAST_CHAR   '~'

/*******************************************************************************
 *                                  OBJETOS
 ******************************************************************************/
// Tabla desde ' ' (0x20) hasta '~' (0x7E)
static const uint8_t font[LAST_CHAR - FIRST_CHAR + 1] = {
	/* ' ' */ 0x00, /* !  */ 0x86, /* "  */ 0x22, /* #  */ 0x40,
	/* $   */ 0x6D, /* %  */ 0x40, /* &  */ 0x40, /* '  */ 0x02,
	/* (   */ 0x39, /* )  */ 0x0F, /* *  */ 0x63, /* +  */ 0x40,
	/* ,   */ 0x80, /* -  */ 0x40, /* .  */ 0x80, /* /  */ 0x52,
	/* 0   */ 0x3F, /* 1  */ 0x06, /* 2  */ 0x5B, /* 3  */ 0x4F,
	/* 4   */ 0x66, /* 5  */ 0x6D, /* 6  */ 0x7D, /* 7  */ 0x07,
	/* 8   */ 0x7F, /* 9  */ 0x6F, /* :  */ 0x48, /* ;  */ 0x48,
	/* <   */ 0x58, /* =  */ 0x48, /* >  */ 0x4C, /* ?  */ 0x53,
	/* @   */ 0x7B, /* A  */ 0x77, /* B  */ 0x7C, /* C  */ 0x39,
	/* D   */ 0x5E, /* E  */ 0x79, /* F  */ 0x71, /* G  */ 0x3D,
	/* H   */ 0x76, /* I  */ 0x30, /* J  */ 0x1E, /* K  */ 0x75,
	/* L   */ 0x38, /* M  */ 0x37, /* N  */ 0x37, /* O  */ 0x3F,
	/* P   */ 0x73, /* Q  */ 0x67, /* R  */ 0x50, /* S  */ 0x6D,
	/* T   */ 0x78, /* U  */ 0x3E, /* V  */ 0x3E, /* W  */ 0x2A,
	/* X   */ 0x76, /* Y  */ 0x6E, /* Z  */ 0x5B, /* [  */ 0x39,
	/* \   */ 0x64, /* ]  */ 0x0F, /* ^  */ 0x23, /* _  */ 0x08,
	/* `   */ 0x20, /* a  */ 0x5F, /* b  */ 0x7C, /* c  */ 0x58,
	/* d   */ 0x5E, /* e  */ 0x7B, /* f  */ 0x71, /* g  */ 0x6F,
	/* h   */ 0x74, /* i  */ 0x10, /* j  */ 0x0E, /* k  */ 0x75,
	/* l   */ 0x30, /* m  */ 0x54, /* n  */ 0x54, /* o  */ 0x5C,
	/* p   */ 0x73, /* q  */ 0x67, /* r  */ 0x50, /* s  */ 0x6D,
	/* t   */ 0x78, /* u  */ 0x1C, /* v  */ 0x1C, /* w  */ 0x2A,
	/* x   */ 0x76, /* y  */ 0x6E, /* z  */ 0x5B, /* {  */ 0x39,
	/* |   */ 0x30, /* }  */ 0x0F, /* ~  */ 0x00,  // '~' no prende nada (como en el TP1)
};

/*******************************************************************************
 *                                 FUNCIONES
 ******************************************************************************/
seg7_t binary_to_seg7(uint8_t binary_data)
{
	static const char hex[16] = { '0','1','2','3','4','5','6','7','8','9','A','b','C','d','E','F' };
	return ascii_to_seg7(hex[binary_data & 0x0Fu]);
}

seg7_t ascii_to_seg7(char caracter)
{
	seg7_t out;
	if ((caracter >= FIRST_CHAR) && (caracter <= LAST_CHAR))
	{
		out.bits = font[caracter - FIRST_CHAR];
	}
	else if (caracter == 0)
	{
		out.bits = 0u;		// nada
	}
	else
	{
		out.bits = SEG_G;	// si no es un caracter definido, pone un guion
	}
	return out;
}

uint8_t seg7_to_board(seg7_t segments, const uint8_t wiring[8])
{
	uint8_t out = 0u;
	for (uint8_t i = 0; i < 8u; i++)
	{
		if (segments.bits & (1u << i))
		{
			out |= (uint8_t)(1u << (wiring[i] & 7u));
		}
	}
	return out;
}
