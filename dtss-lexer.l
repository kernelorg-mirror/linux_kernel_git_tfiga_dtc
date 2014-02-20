/*
 * (C) Copyright David Gibson <dwg-8fk3Idey6ehBDgjK7y7TUQ@public.gmane.org>, IBM Corporation.  2005.
 *
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307
 *                                                                   USA
 */

%option noyywrap nounput noinput never-interactive prefix="dtss_yy"

%x INCLUDE
%x BYTESTRING
%x PROPNODENAME
%s V1

PROPNODECHAR	[a-zA-Z0-9,._+*$#?^@-]
PATHCHAR	({PROPNODECHAR}|[/])
LABEL		[a-zA-Z_][a-zA-Z0-9_]*
STRING		\"([^\\"]|\\.)*\"
CHAR_LITERAL	'([^']|\\')*'
WS		[[:space:]]
COMMENT		"/*"([^*]|\*+[^*/])*\*+"/"
LINECOMMENT	"//".*\n

%{
#include "dtc.h"
#include "srcpos.h"

#define DTSS_YYLTYPE struct srcpos

#include "dtss-parser.tab.h"

DTSS_YYLTYPE dtss_yylloc;
extern bool treesource_error;

/* CAUTION: this will stop working if we ever use dtss_yyless() or dtss_yyunput() */
#define	YY_USER_ACTION \
	{ \
		srcpos_update(&dtss_yylloc, dtss_yytext, dtss_yyleng); \
	}

/* #define LEXDEBUG	1 */

#ifdef LEXDEBUG
#define DPRINT(fmt, ...)	fprintf(stderr, fmt, ##__VA_ARGS__)
#else
#define DPRINT(fmt, ...)	do { } while (0)
#endif

static int dts_version = 1;

#define BEGIN_DEFAULT()		DPRINT("<V1>\n"); \
				BEGIN(V1); \

static void push_input_file(const char *filename);
static bool pop_input_file(void);
static void lexical_error(const char *fmt, ...);
%}

%%
<*>"/include/"{WS}*{STRING} {
			char *name = strchr(dtss_yytext, '\"') + 1;
			dtss_yytext[dtss_yyleng-1] = '\0';
			push_input_file(name);
		}

<*>^"#"(line)?[ \t]+[0-9]+[ \t]+{STRING}([ \t]+[0-9]+)? {
			char *line, *tmp, *fn;
			/* skip text before line # */
			line = dtss_yytext;
			while (!isdigit(*line))
				line++;
			/* skip digits in line # */
			tmp = line;
			while (!isspace(*tmp))
				tmp++;
			/* "NULL"-terminate line # */
			*tmp = '\0';
			/* start of filename */
			fn = strchr(tmp + 1, '"') + 1;
			/* strip trailing " from filename */
			tmp = strchr(fn, '"');
			*tmp = 0;
			/* -1 since #line is the number of the next line */
			srcpos_set_line(xstrdup(fn), atoi(line) - 1);
		}

<*><<EOF>>		{
			if (!pop_input_file()) {
				yyterminate();
			}
		}

<*>{STRING}	{
			DPRINT("String: %s\n", dtss_yytext);
			dtss_yylval.data = data_copy_escape_string(dtss_yytext+1,
					dtss_yyleng-2);
			return DT_STRING;
		}

<*>"/dtss-v1/"	{
			DPRINT("Keyword: /dtss-v1/\n");
			dts_version = 0x8001;
			BEGIN_DEFAULT();
			return DTSS_V1;
		}

<*>"/bits/"	{
			DPRINT("Keyword: /bits/\n");
			BEGIN_DEFAULT();
			return DT_BITS;
		}

<*>"/delete-property/"	{
			DPRINT("Keyword: /delete-property/\n");
			DPRINT("<PROPNODENAME>\n");
			BEGIN(PROPNODENAME);
			return DT_DEL_PROP;
		}

<*>"/delete-node/"	{
			DPRINT("Keyword: /delete-node/\n");
			DPRINT("<PROPNODENAME>\n");
			BEGIN(PROPNODENAME);
			return DT_DEL_NODE;
		}

<*>"/match/"	{
			DPRINT("Keyword: /match/\n");
			return DTSS_MATCH;
		}

<*>"/require/"	{
			DPRINT("Keyword: /require/\n");
			return DTSS_REQUIRE;
		}

<*>"/use/"	{
			DPRINT("Keyword: /use/\n");
			return DTSS_USE;
		}

<*>"/incomplete/"	{
			DPRINT("Keyword: /incomplete/\n");
			return DTSS_INCOMPLETE;
		}

<*>"/optional/"	{
			DPRINT("Keyword: /optional/\n");
			return DTSS_OPTIONAL;
		}

<V1>([0-9]+|0[xX][0-9a-fA-F]+)(U|L|UL|LL|ULL)? {
			char *e;
			DPRINT("Integer Literal: '%s'\n", yytext);

			errno = 0;
			dtss_yylval.integer = strtoull(yytext, &e, 0);

			assert(!(*e) || !e[strspn(e, "UL")]);

			if (errno == ERANGE)
				lexical_error("Integer literal '%s' out of range",
					      yytext);
			else
				/* ERANGE is the only strtoull error triggerable
				 *  by strings matching the pattern */
				assert(errno == 0);
			return DT_LITERAL;
		}

<*>{CHAR_LITERAL}	{
			struct data d;
			DPRINT("Character literal: %s\n", yytext);

			d = data_copy_escape_string(yytext+1, yyleng-2);
			if (d.len == 1) {
				lexical_error("Empty character literal");
				dtss_yylval.integer = 0;
				return DT_CHAR_LITERAL;
			}

			dtss_yylval.integer = (unsigned char)d.val[0];

			if (d.len > 2)
				lexical_error("Character literal has %d"
					      " characters instead of 1",
					      d.len - 1);

			return DT_CHAR_LITERAL;
		}

<*>\&{LABEL}	{	/* label reference */
			DPRINT("Ref: %s\n", dtss_yytext+1);
			dtss_yylval.labelref = xstrdup(dtss_yytext+1);
			return DT_REF;
		}

<*>"&{/"{PATHCHAR}*\}	{	/* new-style path reference */
			dtss_yytext[dtss_yyleng-1] = '\0';
			DPRINT("Ref: %s\n", dtss_yytext+2);
			dtss_yylval.labelref = xstrdup(dtss_yytext+2);
			return DT_REF;
		}

<BYTESTRING>[0-9a-fA-F]{2} {
			dtss_yylval.byte = strtol(dtss_yytext, NULL, 16);
			DPRINT("Byte: %02x\n", (int)dtss_yylval.byte);
			return DT_BYTE;
		}

<BYTESTRING>"]"	{
			DPRINT("/BYTESTRING\n");
			BEGIN_DEFAULT();
			return ']';
		}

<PROPNODENAME>\\?{PROPNODECHAR}+ {
			DPRINT("PropNodeName: %s\n", dtss_yytext);
			dtss_yylval.propnodename = xstrdup((dtss_yytext[0] == '\\') ?
							dtss_yytext + 1 : dtss_yytext);
			BEGIN_DEFAULT();
			return DT_PROPNODENAME;
		}

<*>{WS}+	/* eat whitespace */
<*>{COMMENT}+	/* eat C-style comments */
<*>{LINECOMMENT}+ /* eat C++-style comments */

<*>.		{
			DPRINT("Char: %c (\\x%02x)\n", dtss_yytext[0],
				(unsigned)dtss_yytext[0]);
			if (dtss_yytext[0] == '[') {
				DPRINT("<BYTESTRING>\n");
				BEGIN(BYTESTRING);
			}
			if ((dtss_yytext[0] == '{')
			    || (dtss_yytext[0] == ';')) {
				DPRINT("<PROPNODENAME>\n");
				BEGIN(PROPNODENAME);
			}
			return dtss_yytext[0];
		}

%%

static void push_input_file(const char *filename)
{
	assert(filename);

	srcfile_push(filename);

	dtss_yyin = current_srcfile->f;

	dtss_yypush_buffer_state(dtss_yy_create_buffer(dtss_yyin, YY_BUF_SIZE));
}


static bool pop_input_file(void)
{
	if (srcfile_pop() == 0)
		return false;

	dtss_yypop_buffer_state();
	dtss_yyin = current_srcfile->f;

	return true;
}

static void lexical_error(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	srcpos_verror(&dtss_yylloc, "Lexical error", fmt, ap);
	va_end(ap);

	treesource_error = true;
}
