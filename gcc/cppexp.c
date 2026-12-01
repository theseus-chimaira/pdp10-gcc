/* Parse C expressions for cpplib.
   Copyright (C) 1987, 1992, 1994, 1995, 1997, 1998, 1999, 2000, 2001,
   2002 Free Software Foundation.
   Contributed by Per Bothner, 1994.

This program is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the
Free Software Foundation; either version 2, or (at your option) any
later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, 59 Temple Place - Suite 330,
Boston, MA 02111-1307, USA.  */

#include "config.h"
#include "system.h"
#include "cpplib.h"
#include "cpphash.h"

/* Preprocessing integers have the target's intmax_t/uintmax_t precision,
   not the precision of the machine running cpplib.  Store their value
   modulo 2^precision in two unsigned host words.  No signed host
   arithmetic or shifts by a full host word are required.  */
typedef unsigned HOST_WIDEST_INT num_word;
typedef struct cpp_num
{
  num_word low, high;
} cpp_num;

#define NUM_BITS HOST_BITS_PER_WIDEST_INT

static cpp_num
num_word_value (num_word low)
{
  cpp_num n;
  n.low = low;
  n.high = 0;
  return n;
}

static int
num_nonzero (cpp_num a)
{
  return a.low != 0 || a.high != 0;
}

static int
num_ucmp (cpp_num a, cpp_num b)
{
  if (a.high != b.high)
    return a.high < b.high ? -1 : 1;
  if (a.low != b.low)
    return a.low < b.low ? -1 : 1;
  return 0;
}

static cpp_num
num_and (cpp_num a, cpp_num b)
{
  a.low &= b.low;
  a.high &= b.high;
  return a;
}

static cpp_num
num_or (cpp_num a, cpp_num b)
{
  a.low |= b.low;
  a.high |= b.high;
  return a;
}

static cpp_num
num_xor (cpp_num a, cpp_num b)
{
  a.low ^= b.low;
  a.high ^= b.high;
  return a;
}

/* Untruncated two-word operations.  Callers normalize at the target
   precision boundary.  The unsigned carry and borrow are well defined. */
static cpp_num
num_add (cpp_num a, cpp_num b)
{
  cpp_num r;
  r.low = a.low + b.low;
  r.high = a.high + b.high + (r.low < a.low);
  return r;
}

static cpp_num
num_sub (cpp_num a, cpp_num b)
{
  cpp_num r;
  r.low = a.low - b.low;
  r.high = a.high - b.high - (a.low < b.low);
  return r;
}

static cpp_num
num_lshift (cpp_num a, unsigned int n)
{
  cpp_num r;
  if (n == 0)
    return a;
  if (n >= 2 * NUM_BITS)
    return num_word_value (0);
  if (n >= NUM_BITS)
    {
      r.high = a.low << (n - NUM_BITS);
      r.low = 0;
    }
  else
    {
      r.high = (a.high << n) | (a.low >> (NUM_BITS - n));
      r.low = a.low << n;
    }
  return r;
}

static cpp_num
num_rshift (cpp_num a, unsigned int n)
{
  cpp_num r;
  if (n == 0)
    return a;
  if (n >= 2 * NUM_BITS)
    return num_word_value (0);
  if (n >= NUM_BITS)
    {
      r.low = a.high >> (n - NUM_BITS);
      r.high = 0;
    }
  else
    {
      r.low = (a.low >> n) | (a.high << (NUM_BITS - n));
      r.high = a.high >> n;
    }
  return r;
}

static cpp_num
num_mask (unsigned int precision)
{
  cpp_num n;
  n.low = n.high = (num_word) -1;
  return num_rshift (n, 2 * NUM_BITS - precision);
}

static cpp_num
num_trim (cpp_num a, unsigned int precision)
{
  return num_and (a, num_mask (precision));
}

static int
num_negative (cpp_num a, unsigned int precision)
{
  return num_nonzero (num_rshift (a, precision - 1));
}

static cpp_num
num_negate (cpp_num a, unsigned int precision)
{
  return num_trim (num_sub (num_word_value (0), a), precision);
}

static cpp_num
num_from_char (HOST_WIDE_INT c, int unsignedp, unsigned int precision)
{
  cpp_num n;
  n.low = (num_word) c;
  n.high = !unsignedp && c < 0 ? (num_word) -1 : 0;
  return num_trim (n, precision);
}

static int
num_cmp (cpp_num a, cpp_num b, int unsignedp, unsigned int precision)
{
  if (!unsignedp)
    {
      int na = num_negative (a, precision);
      int nb = num_negative (b, precision);
      if (na != nb)
        return na ? -1 : 1;
    }
  return num_ucmp (a, b);
}

static cpp_num
num_arshift (cpp_num a, unsigned int n, int unsignedp,
             unsigned int precision)
{
  int negative = !unsignedp && num_negative (a, precision);
  cpp_num r = num_rshift (a, n);
  if (negative)
    {
      cpp_num mask = num_mask (precision);
      r = num_or (r, num_xor (mask, num_rshift (mask, n)));
    }
  return r;
}

/* Unsigned division by a nonzero divisor.  Align the divisor with the
   dividend without ever shifting it past the high end of a word pair.
   Small values use the host's ordinary division. */
static cpp_num
num_divmod (cpp_num a, cpp_num b, cpp_num *remainder)
{
  cpp_num q = num_word_value (0);
  unsigned int shift = 0;

  if (b.high == 0 && a.high == 0)
    {
      q.low = a.low / b.low;
      *remainder = num_word_value (a.low % b.low);
      return q;
    }
  if (num_ucmp (a, b) >= 0)
    {
      cpp_num half = num_rshift (a, 1);
      while (num_ucmp (b, half) <= 0)
        {
          b = num_lshift (b, 1);
          ++shift;
        }
      for (;;)
        {
          q = num_lshift (q, 1);
          if (num_ucmp (a, b) >= 0)
            {
              a = num_sub (a, b);
              q.low |= 1;
            }
          if (shift == 0)
            break;
          --shift;
          b = num_rshift (b, 1);
        }
    }
  *remainder = a;
  return q;
}

/* Multiply modulo the two-word host representation.  The ordinary
   small-number path avoids a bit loop for most preprocessing inputs. */
static cpp_num
num_mul (cpp_num a, cpp_num b)
{
  cpp_num r = num_word_value (0);
  if (a.high == 0 && b.high == 0
      && (b.low == 0 || a.low <= (num_word) -1 / b.low))
    return num_word_value (a.low * b.low);
  while (num_nonzero (b))
    {
      if (b.low & 1)
        r = num_add (r, a);
      b = num_rshift (b, 1);
      a = num_lshift (a, 1);
    }
  return r;
}

static cpp_num
num_signed_limit (unsigned int precision, int negative)
{
  cpp_num sign = num_lshift (num_word_value (1), precision - 1);
  return negative ? sign : num_sub (sign, num_word_value (1));
}

static void integer_overflow PARAMS ((cpp_reader *));

static cpp_num
num_product (cpp_reader *pfile, cpp_num a, cpp_num b, int unsignedp,
             int skip_evaluation)
{
  unsigned int precision = CPP_OPTION (pfile, precision);
  if (!unsignedp && !skip_evaluation && num_nonzero (a)
      && num_nonzero (b))
    {
      int na = num_negative (a, precision);
      int nb = num_negative (b, precision);
      cpp_num x = na ? num_negate (a, precision) : a;
      cpp_num y = nb ? num_negate (b, precision) : b;
      cpp_num remainder;
      cpp_num limit = num_divmod (num_signed_limit (precision, na != nb),
                                  y, &remainder);
      if (num_ucmp (x, limit) > 0)
        integer_overflow (pfile);
    }
  return num_trim (num_mul (a, b), precision);
}

static cpp_num
num_quotient (cpp_reader *pfile, cpp_num a, cpp_num b, int unsignedp,
              int modulo)
{
  unsigned int precision = CPP_OPTION (pfile, precision);
  int na = !unsignedp && num_negative (a, precision);
  int nb = !unsignedp && num_negative (b, precision);
  cpp_num remainder, quotient;

  if (na)
    a = num_negate (a, precision);
  if (nb)
    b = num_negate (b, precision);
  quotient = num_divmod (a, b, &remainder);
  if (!unsignedp && na == nb && num_negative (quotient, precision))
    integer_overflow (pfile);
  if (modulo)
    return na ? num_negate (remainder, precision) : remainder;
  return na != nb ? num_negate (quotient, precision) : quotient;
}

/* Retain the traditional negative-count reverse-shift extension.
   Counts outside the target width never reach a host shift operator. */
static cpp_num
num_shift (cpp_reader *pfile, cpp_num a, cpp_num count, int unsignedp,
           int count_unsignedp, int left, int skip_evaluation)
{
  unsigned int precision = CPP_OPTION (pfile, precision);
  unsigned int n;
  cpp_num r;

  if (!count_unsignedp && num_negative (count, precision))
    {
      left = !left;
      count = num_negate (count, precision);
    }
  n = count.high || count.low >= precision ? precision : count.low;
  if (!left)
    return num_arshift (a, n, unsignedp, precision);
  r = num_trim (num_lshift (a, n), precision);
  if (!unsignedp && !skip_evaluation
      && (n == precision ? num_nonzero (a)
          : num_ucmp (num_arshift (r, n, 0, precision), a) != 0))
    integer_overflow (pfile);
  return r;
}

static struct op parse_number PARAMS ((cpp_reader *, const cpp_token *));
static struct op parse_defined PARAMS ((cpp_reader *));
static struct op lex PARAMS ((cpp_reader *, int));
static const unsigned char *op_as_text PARAMS ((cpp_reader *, enum cpp_ttype));

struct op
{
  enum cpp_ttype op;
  U_CHAR prio;         /* Priority of op.  */
  U_CHAR flags;
  U_CHAR unsignedp;    /* True if value should be treated as unsigned.  */
  cpp_num value;       /* The value logically "right" of op.  */
};

/* There is no "error" token, but we can't get comments in #if, so we can
   abuse that token type.  */
#define CPP_ERROR CPP_COMMENT

/* With -O2, gcc appears to produce nice code, moving the error
   message load and subsequent jump completely out of the main path.  */
#define SYNTAX_ERROR(msgid) \
  do { cpp_error (pfile, DL_ERROR, msgid); goto syntax_error; } while(0)
#define SYNTAX_ERROR2(msgid, arg) \
  do { cpp_error (pfile, DL_ERROR, msgid, arg); goto syntax_error; } while(0)

struct suffix
{
  const unsigned char s[4];
  const unsigned char u;
  const unsigned char l;
};

static const struct suffix vsuf_1[] = {
  { "u", 1, 0 }, { "U", 1, 0 },
  { "l", 0, 1 }, { "L", 0, 1 }
};

static const struct suffix vsuf_2[] = {
  { "ul", 1, 1 }, { "UL", 1, 1 }, { "uL", 1, 1 }, { "Ul", 1, 1 },
  { "lu", 1, 1 }, { "LU", 1, 1 }, { "Lu", 1, 1 }, { "lU", 1, 1 },
  { "ll", 0, 2 }, { "LL", 0, 2 }
};

static const struct suffix vsuf_3[] = {
  { "ull", 1, 2 }, { "ULL", 1, 2 }, { "uLL", 1, 2 }, { "Ull", 1, 2 },
  { "llu", 1, 2 }, { "LLU", 1, 2 }, { "LLu", 1, 2 }, { "llU", 1, 2 }
};

/* Parse and convert what is presumably an integer in TOK.  Accepts
   decimal, hex, or octal with or without size suffixes.  Returned op
   is CPP_ERROR on error, otherwise it is a CPP_NUMBER.  */
static struct op
parse_number (pfile, tok)
     cpp_reader *pfile;
     const cpp_token *tok;
{
  struct op op;
  const U_CHAR *start = tok->val.str.text;
  const U_CHAR *end = start + tok->val.str.len;
  const U_CHAR *p = start;
  int c = 0, i, nsuff;
  cpp_num n = num_word_value (0);
  cpp_num max = num_mask (CPP_OPTION (pfile, precision));
  cpp_num threshold, remainder;
  int threshold_ready = 0;
  int base = 10;
  int overflow = 0;
  int digit, largest_digit = 0;
  const struct suffix *sufftab;

  op.unsignedp = 0;

  if (p[0] == '0')
    {
      if (end - start >= 3 && (p[1] == 'x' || p[1] == 'X'))
	{
	  p += 2;
	  base = 16;
	}
      else
	{
	  p += 1;
	  base = 8;
	}
    }

  for(; p < end; p++)
    {
      c = *p;

      if (ISDIGIT (c)
	  || (base == 16 && ISXDIGIT (c)))
	digit = hex_value (c);
      else
	break;

      if (largest_digit < digit)
	largest_digit = digit;
      /* Fast path while the value fits in one host word.  For larger
         values check the exact target limit before multiply and add. */
      if (!n.high && n.low <= ((num_word) -1 - digit) / base)
        {
          n.low = n.low * base + digit;
          overflow |= num_ucmp (n, max) > 0;
        }
      else
        {
          int cmp;
          if (!threshold_ready)
            {
              threshold = num_divmod (max, num_word_value (base),
                                      &remainder);
              threshold_ready = 1;
            }
          cmp = num_ucmp (n, threshold);
          overflow |= cmp > 0 || (cmp == 0 && digit > remainder.low);
          n = num_add (num_mul (n, num_word_value (base)),
                       num_word_value (digit));
        }
      n = num_and (n, max);
    }

  if (p < end)
    {
      /* Check for a floating point constant.  Note that float constants
	 with an exponent or suffix but no decimal point are technically
	 invalid (C99 6.4.4.2) but accepted elsewhere.  */
      if ((c == '.' || c == 'F' || c == 'f')
	  || (base == 10 && (c == 'E' || c == 'e')
	      && p+1 < end && (p[1] == '+' || p[1] == '-'))
	  || (base == 16 && (c == 'P' || c == 'p')
	      && p+1 < end && (p[1] == '+' || p[1] == '-')))
	SYNTAX_ERROR ("floating point numbers are not valid in #if");
  
      /* Determine the suffix. l means long, and u means unsigned.
	 See the suffix tables, above.  */
      switch (end - p)
	{
	case 1: sufftab = vsuf_1; nsuff = ARRAY_SIZE (vsuf_1); break;
	case 2: sufftab = vsuf_2; nsuff = ARRAY_SIZE (vsuf_2); break;
	case 3: sufftab = vsuf_3; nsuff = ARRAY_SIZE (vsuf_3); break;
	default: goto invalid_suffix;
	}

      for (i = 0; i < nsuff; i++)
	if (memcmp (p, sufftab[i].s, end - p) == 0)
	  break;
      if (i == nsuff)
	goto invalid_suffix;
      op.unsignedp = sufftab[i].u;

      if (CPP_WTRADITIONAL (pfile)
	  && sufftab[i].u
	  && ! cpp_sys_macro_p (pfile))
	cpp_error (pfile, DL_WARNING, "traditional C rejects the `U' suffix");
      if (sufftab[i].l == 2 && CPP_OPTION (pfile, pedantic)
	  && ! CPP_OPTION (pfile, c99))
	cpp_error (pfile, DL_PEDWARN,
		   "too many 'l' suffixes in integer constant");
    }
  
  if (base <= largest_digit)
    cpp_error (pfile, DL_PEDWARN,
	       "integer constant contains digits beyond the radix");

  if (overflow)
    cpp_error (pfile, DL_PEDWARN, "integer constant out of range");

  /* If too big to be signed, consider it unsigned.  */
  else if (num_negative (n, CPP_OPTION (pfile, precision)) && !op.unsignedp)
    {
      if (base == 10)
	cpp_error (pfile, DL_WARNING,
		   "integer constant is so large that it is unsigned");
      op.unsignedp = 1;
    }

  op.value = n;
  op.op = CPP_NUMBER;
  return op;

 invalid_suffix:
  cpp_error (pfile, DL_ERROR, "invalid suffix '%.*s' on integer constant",
	     (int) (end - p), p);
 syntax_error:
  op.op = CPP_ERROR;
  return op;
}

/* Handle meeting "defined" in a preprocessor expression.  */
static struct op
parse_defined (pfile)
     cpp_reader *pfile;
{
  int paren = 0;
  cpp_hashnode *node = 0;
  const cpp_token *token;
  struct op op;
  cpp_context *initial_context = pfile->context;

  /* Don't expand macros.  */
  pfile->state.prevent_expansion++;

  token = cpp_get_token (pfile);
  if (token->type == CPP_OPEN_PAREN)
    {
      paren = 1;
      token = cpp_get_token (pfile);
    }

  if (token->type == CPP_NAME)
    {
      node = token->val.ident.node;
      if (paren && cpp_get_token (pfile)->type != CPP_CLOSE_PAREN)
	{
	  cpp_error (pfile, DL_ERROR, "missing ')' after \"defined\"");
	  node = 0;
	}
    }
  else
    {
      cpp_error (pfile, DL_ERROR,
		 "operator \"defined\" requires an identifier");
      if (token->flags & NAMED_OP)
	{
	  cpp_token op;

	  op.flags = 0;
	  op.type = token->type;
	  cpp_error (pfile, DL_ERROR,
		     "(\"%s\" is an alternative token for \"%s\" in C++)",
		     cpp_token_as_text (pfile, token),
		     cpp_token_as_text (pfile, &op));
	}
    }

  if (!node)
    op.op = CPP_ERROR;
  else
    {
      if (pfile->context != initial_context)
	cpp_error (pfile, DL_WARNING,
		   "this use of \"defined\" may not be portable");

      op.value = num_word_value (node->type == NT_MACRO);
      op.unsignedp = 0;
      op.op = CPP_NUMBER;

      /* A possible controlling macro of the form #if !defined ().
	 _cpp_parse_expr checks there was no other junk on the line.  */
      pfile->mi_ind_cmacro = node;
    }

  pfile->state.prevent_expansion--;
  return op;
}

/* Read a token.  The returned type is CPP_NUMBER for a valid number
   (an interpreted preprocessing number or character constant, or the
   result of the "defined" or "#" operators), CPP_ERROR on error,
   CPP_EOF, or the type of an operator token.  */
static struct op
lex (pfile, skip_evaluation)
     cpp_reader *pfile;
     int skip_evaluation;
{
  struct op op;
  const cpp_token *token = cpp_get_token (pfile);

  switch (token->type)
    {
    case CPP_NUMBER:
      return parse_number (pfile, token);

    case CPP_CHAR:
    case CPP_WCHAR:
      {
	unsigned int chars_seen;

	if (token->type == CPP_CHAR)
	  op.unsignedp = 0;
	else
	  op.unsignedp = WCHAR_UNSIGNED;
	op.op = CPP_NUMBER;
	op.value = num_from_char (cpp_interpret_charconst (pfile, token, 1,
                                                          &chars_seen),
                                  op.unsignedp, CPP_OPTION (pfile, precision));
	return op;
      }

    case CPP_STRING:
    case CPP_WSTRING:
      SYNTAX_ERROR ("string constants are not valid in #if");

    case CPP_OTHER:
      if (ISGRAPH (token->val.c))
	SYNTAX_ERROR2 ("invalid character '%c' in #if", token->val.c);
      else
	SYNTAX_ERROR2 ("invalid character '\\%03o' in #if", token->val.c);

    case CPP_NAME:
      if (token->val.ident.node == pfile->spec_nodes.n_defined)
	return parse_defined (pfile);
      else if (CPP_OPTION (pfile, cplusplus)
	       && (token->val.ident.node == pfile->spec_nodes.n_true
		   || token->val.ident.node == pfile->spec_nodes.n_false))
	{
	  op.op = CPP_NUMBER;
	  op.unsignedp = 0;
	  op.value = num_word_value (token->val.ident.node == pfile->spec_nodes.n_true);

	  /* Warn about use of true or false in #if when pedantic
	     and stdbool.h has not been included.  */
	  if (CPP_PEDANTIC (pfile)
	      && ! cpp_defined (pfile, DSC("__bool_true_false_are_defined")))
	    cpp_error (pfile, DL_PEDWARN,
		       "ISO C++ does not permit \"%s\" in #if",
		       NODE_NAME (token->val.ident.node));
	  return op;
	}
      else
	{
	  op.op = CPP_NUMBER;
	  op.unsignedp = 0;
	  op.value = num_word_value (0);

	  if (CPP_OPTION (pfile, warn_undef) && !skip_evaluation)
	    cpp_error (pfile, DL_WARNING, "\"%s\" is not defined",
		       NODE_NAME (token->val.ident.node));
	  return op;
	}

    case CPP_HASH:
      {
	int temp;

	op.op = CPP_NUMBER;
	if (_cpp_test_assertion (pfile, &temp))
	  op.op = CPP_ERROR;
	op.unsignedp = 0;
	op.value = num_word_value (temp);
	return op;
      }

    default:
      if (((int) token->type > (int) CPP_EQ
	   && (int) token->type < (int) CPP_PLUS_EQ)
	  || token->type == CPP_EOF)
	{
	  op.op = token->type;
	  return op;
	}

      SYNTAX_ERROR2 ("\"%s\" is not valid in #if expressions",
		     cpp_token_as_text (pfile, token));
    }

 syntax_error:
  op.op = CPP_ERROR;
  return op;
}

/* Warn if appropriate on overflow.  */
static void
integer_overflow (pfile)
     cpp_reader *pfile;
{
  if (CPP_PEDANTIC (pfile))
    cpp_error (pfile, DL_PEDWARN,
	       "integer overflow in preprocessor expression");
}

/* Operator precedence and flags table.

After an operator is returned from the lexer, if it has priority less
than or equal to the operator on the top of the stack, we reduce the
stack by one operator and repeat the test.  Since equal priorities
reduce, this is naturally left-associative.

We handle right-associative operators by clearing the lower bit of all
left-associative operators, and setting it for right-associative ones.
After the reduction phase of a new operator, just before it is pushed
onto the stack, its RIGHT_ASSOC bit is cleared.  The effect is that
during the reduction phase, the current right-associative operator has
a priority one greater than any other operator of otherwise equal
precedence that has been pushed on the top of the stack.  This avoids
a reduction pass, and effectively makes the logic right-associative.

The remaining cases are '(' and ')'.  We handle '(' by skipping the
reduction phase completely.  ')' is given lower priority than
everything else, including '(', effectively forcing a reduction of the
parenthesised expression.  If there is no matching '(', the stack will
be reduced all the way to the beginning, exiting the parser in the
same way as the ultra-low priority end-of-expression dummy operator.
The exit code checks to see if the operator that caused it is ')', and
if so outputs an appropriate error message.

The parser assumes all shifted operators require a right operand
unless the flag NO_R_OPERAND is set, and similarly for NO_L_OPERAND.
These semantics are automatically checked, any extra semantics need to
be handled with operator-specific code.  */

#define FLAG_BITS  8
#define FLAG_MASK ((1 << FLAG_BITS) - 1)
#define PRIO_SHIFT (FLAG_BITS + 1)
#define EXTRACT_PRIO(CNST) ((CNST) >> FLAG_BITS)
#define EXTRACT_FLAGS(CNST) ((CNST) & FLAG_MASK)

/* Flags.  */
#define HAVE_VALUE     (1 << 0)
#define NO_L_OPERAND   (1 << 1)
#define NO_R_OPERAND   (1 << 2)
#define SHORT_CIRCUIT  (1 << 3)

/* Priority and flag combinations.  */
#define RIGHT_ASSOC         (1 << FLAG_BITS)
#define FORCE_REDUCE_PRIO   (0 << PRIO_SHIFT)
#define CLOSE_PAREN_PRIO    (1 << PRIO_SHIFT)
#define OPEN_PAREN_PRIO    ((2 << PRIO_SHIFT) | NO_L_OPERAND)
#define COMMA_PRIO          (3 << PRIO_SHIFT)
#define COND_PRIO          ((4 << PRIO_SHIFT) | RIGHT_ASSOC | SHORT_CIRCUIT)
#define COLON_PRIO         ((5 << PRIO_SHIFT) | SHORT_CIRCUIT)
#define OROR_PRIO          ((6 << PRIO_SHIFT) | SHORT_CIRCUIT)
#define ANDAND_PRIO        ((7 << PRIO_SHIFT) | SHORT_CIRCUIT)
#define OR_PRIO             (8 << PRIO_SHIFT)
#define XOR_PRIO            (9 << PRIO_SHIFT)
#define AND_PRIO           (10 << PRIO_SHIFT)
#define MINMAX_PRIO	   (11 << PRIO_SHIFT)
#define EQUAL_PRIO         (12 << PRIO_SHIFT)
#define LESS_PRIO          (13 << PRIO_SHIFT)
#define SHIFT_PRIO         (14 << PRIO_SHIFT)
#define PLUS_PRIO          (15 << PRIO_SHIFT)
#define MUL_PRIO           (16 << PRIO_SHIFT)
#define UNARY_PRIO        ((17 << PRIO_SHIFT) | RIGHT_ASSOC | NO_L_OPERAND)

/* Operator to priority map.  Must be in the same order as the first
   N entries of enum cpp_ttype.  */
static const short
op_to_prio[] =
{
  /* EQ */		0,		/* dummy entry - can't happen */
  /* NOT */		UNARY_PRIO,
  /* GREATER */		LESS_PRIO,
  /* LESS */		LESS_PRIO,
  /* PLUS */		UNARY_PRIO,	/* note these two can be unary */
  /* MINUS */		UNARY_PRIO,	/* or binary */
  /* MULT */		MUL_PRIO,
  /* DIV */		MUL_PRIO,
  /* MOD */		MUL_PRIO,
  /* AND */		AND_PRIO,
  /* OR */		OR_PRIO,
  /* XOR */		XOR_PRIO,
  /* RSHIFT */		SHIFT_PRIO,
  /* LSHIFT */		SHIFT_PRIO,
  /* MIN */		MINMAX_PRIO,	/* C++ specific */
  /* MAX */		MINMAX_PRIO,	/* extensions */

  /* COMPL */		UNARY_PRIO,
  /* AND_AND */		ANDAND_PRIO,
  /* OR_OR */		OROR_PRIO,
  /* QUERY */		COND_PRIO,
  /* COLON */		COLON_PRIO,
  /* COMMA */		COMMA_PRIO,
  /* OPEN_PAREN */	OPEN_PAREN_PRIO,
  /* CLOSE_PAREN */	CLOSE_PAREN_PRIO,
  /* EQ_EQ */		EQUAL_PRIO,
  /* NOT_EQ */		EQUAL_PRIO,
  /* GREATER_EQ */	LESS_PRIO,
  /* LESS_EQ */		LESS_PRIO
};

#define COMPARE(OP) \
  top->unsignedp = 0; \
  top->value = num_word_value (num_cmp (v1, v2, unsigned1 | unsigned2, \
                                        precision) OP 0)
#define BITWISE(FN) \
  top->value = FN (v1, v2); \
  top->unsignedp = unsigned1 | unsigned2
#define MINMAX(OP) \
  top->unsignedp = unsigned1 | unsigned2; \
  top->value = num_cmp (v1, v2, top->unsignedp, precision) OP 0 ? v1 : v2
#define UNARY(VALUE, UNSIGNED) \
  top->value = (VALUE); \
  top->unsignedp = (UNSIGNED); \
  top->flags |= HAVE_VALUE
#define SHIFT(LEFT) \
  top->unsignedp = unsigned1; \
  top->value = num_shift (pfile, v1, v2, unsigned1, unsigned2, LEFT, \
                          skip_evaluation)

/* Parse and evaluate a C expression, reading from PFILE.
   Returns the truth value of the expression.  */
int
_cpp_parse_expr (pfile)
     cpp_reader *pfile;
{
  /* The implementation is an operator precedence parser, i.e. a
     bottom-up parser, using a stack for not-yet-reduced tokens.

     The stack base is 'stack', and the current stack pointer is 'top'.
     There is a stack element for each operator (only),
     and the most recently pushed operator is 'top->op'.
     An operand (value) is stored in the 'value' field of the stack
     element of the operator that precedes it.
     In that case the 'flags' field has the HAVE_VALUE flag set.  */

#define INIT_STACK_SIZE 20
  struct op init_stack[INIT_STACK_SIZE];
  struct op *stack = init_stack;
  struct op *limit = stack + INIT_STACK_SIZE;
  struct op *top = stack + 1;
  int skip_evaluation = 0;
  int result;
  unsigned int lex_count, saw_leading_not;
  unsigned int precision = CPP_OPTION (pfile, precision);

  /* Set up detection of #if ! defined().  */
  pfile->mi_ind_cmacro = 0;
  saw_leading_not = 0;
  lex_count = 0;

  /* We've finished when we try to reduce this.  */
  top->op = CPP_EOF;
  /* Nifty way to catch missing '('.  */
  top->prio = EXTRACT_PRIO(CLOSE_PAREN_PRIO);
  /* Avoid missing right operand checks.  */
  top->flags = NO_R_OPERAND;
  top->value = num_word_value (0);
  top->unsignedp = 0;
  stack->value = num_word_value (0);
  stack->unsignedp = 0;
  stack->flags = 0;

  for (;;)
    {
      unsigned int prio;
      unsigned int flags;
      struct op op;

      /* Read a token */
      op = lex (pfile, skip_evaluation);
      lex_count++;

      /* If the token is an operand, push its value and get next
	 token.  If it is an operator, get its priority and flags, and
	 try to reduce the expression on the stack.  */
      switch (op.op)
	{
	case CPP_ERROR:
	  goto syntax_error;
	push_immediate:
	case CPP_NUMBER:
	  /* Push a value onto the stack.  */
	  if (top->flags & HAVE_VALUE)
	    SYNTAX_ERROR ("missing binary operator");
	  top->value = op.value;
	  top->unsignedp = op.unsignedp;
	  top->flags |= HAVE_VALUE;
	  continue;

	case CPP_EOF:	prio = FORCE_REDUCE_PRIO;	break;

	case CPP_NOT:
	  saw_leading_not = lex_count == 1;
	  prio = op_to_prio[op.op];
	  break;
	case CPP_PLUS:
	case CPP_MINUS: prio = PLUS_PRIO;  if (top->flags & HAVE_VALUE) break;
          /* else unary; fall through */
	default:	prio = op_to_prio[op.op];	break;
	}

      /* Separate the operator's code into priority and flags.  */
      flags = EXTRACT_FLAGS(prio);
      prio = EXTRACT_PRIO(prio);
      if (prio == EXTRACT_PRIO(OPEN_PAREN_PRIO))
	goto skip_reduction;

      /* Check for reductions.  Then push the operator.  */
      while (prio <= top->prio)
	{
	  cpp_num v1, v2;
	  unsigned int unsigned1, unsigned2;
	  
	  /* Most operators that can appear on the stack require a
	     right operand.  Check this before trying to reduce.  */
	  if ((top->flags & (HAVE_VALUE | NO_R_OPERAND)) == 0)
	    {
	      if (top->op == CPP_OPEN_PAREN)
		SYNTAX_ERROR ("void expression between '(' and ')'");
	      else
		SYNTAX_ERROR2 ("operator '%s' has no right operand",
			       op_as_text (pfile, top->op));
	    }

	  unsigned2 = top->unsignedp, v2 = top->value;
	  top--;
	  unsigned1 = top->unsignedp, v1 = top->value;

	  /* Now set top->value = (top[1].op)(v1, v2); */
	  switch (top[1].op)
	    {
	    default:
	      cpp_error (pfile, DL_ICE, "impossible operator '%s'",
			 op_as_text (pfile, top[1].op));
	      goto syntax_error;

            case CPP_NOT:        UNARY (num_word_value (!num_nonzero (v2)), 0); break;
            case CPP_COMPL:      UNARY (num_xor (v2, num_mask (precision)), unsigned2); break;
            case CPP_LESS:       COMPARE (<); break;
            case CPP_GREATER:    COMPARE (>); break;
            case CPP_LESS_EQ:    COMPARE (<=); break;
            case CPP_GREATER_EQ: COMPARE (>=); break;
            case CPP_EQ_EQ:      COMPARE (==); break;
            case CPP_NOT_EQ:     COMPARE (!=); break;
            case CPP_AND:        BITWISE (num_and); break;
            case CPP_XOR:        BITWISE (num_xor); break;
            case CPP_OR:         BITWISE (num_or); break;
            case CPP_LSHIFT:     SHIFT (1); break;
            case CPP_RSHIFT:     SHIFT (0); break;
            case CPP_MIN:        MINMAX (<); break;
            case CPP_MAX:        MINMAX (>); break;

            case CPP_PLUS:
              if (!(top->flags & HAVE_VALUE))
                {
                  UNARY (v2, unsigned2);
                  if (CPP_WTRADITIONAL (pfile))
                    cpp_error (pfile, DL_WARNING,
                               "traditional C rejects the unary plus operator");
                }
              else
                {
                  top->value = num_trim (num_add (v1, v2), precision);
                  top->unsignedp = unsigned1 | unsigned2;
                  if (!top->unsignedp && !skip_evaluation
                      && num_negative (v1, precision) == num_negative (v2, precision)
                      && num_negative (v1, precision) != num_negative (top->value, precision))
                    integer_overflow (pfile);
                }
              break;
            case CPP_MINUS:
              if (!(top->flags & HAVE_VALUE))
                {
                  UNARY (num_negate (v2, precision), unsigned2);
                  if (!skip_evaluation && !unsigned2
                      && num_negative (v2, precision)
                      && num_negative (top->value, precision))
                    integer_overflow (pfile);
                }
              else
                {
                  top->value = num_trim (num_sub (v1, v2), precision);
                  top->unsignedp = unsigned1 | unsigned2;
                  if (!top->unsignedp && !skip_evaluation
                      && num_negative (v1, precision) != num_negative (v2, precision)
                      && num_negative (v1, precision) != num_negative (top->value, precision))
                    integer_overflow (pfile);
                }
              break;
            case CPP_MULT:
              top->unsignedp = unsigned1 | unsigned2;
              top->value = num_product (pfile, v1, v2, top->unsignedp,
                                        skip_evaluation);
              break;
            case CPP_DIV:
            case CPP_MOD:
              /* Even an unevaluated operand contributes its signedness
                 to a conditional expression. */
              top->unsignedp = unsigned1 | unsigned2;
              if (skip_evaluation)
                top->value = num_word_value (0);
              else
                {
                  if (!num_nonzero (v2))
                    SYNTAX_ERROR ("division by zero in #if");
                  top->value = num_quotient (pfile, v1, v2, top->unsignedp,
                                             top[1].op == CPP_MOD);
                }
              break;

	    case CPP_OR_OR:
	      top->value = num_word_value (num_nonzero (v1) || num_nonzero (v2));
	      top->unsignedp = 0;
	      if (num_nonzero (v1)) skip_evaluation--;
	      break;
	    case CPP_AND_AND:
	      top->value = num_word_value (num_nonzero (v1) && num_nonzero (v2));
	      top->unsignedp = 0;
	      if (!num_nonzero (v1)) skip_evaluation--;
	      break;
	    case CPP_COMMA:
	      if (CPP_PEDANTIC (pfile))
		cpp_error (pfile, DL_PEDWARN,
			   "comma operator in operand of #if");
	      top->value = v2;
	      top->unsignedp = unsigned2;
	      break;
	    case CPP_QUERY:
	      SYNTAX_ERROR ("syntax error '?' without following ':'");
	    case CPP_COLON:
	      if (top[0].op != CPP_QUERY)
		SYNTAX_ERROR ("syntax error ':' without preceding '?'");
	      top--;
	      if (num_nonzero (top->value)) skip_evaluation--;
	      top->value = num_nonzero (top->value) ? v1 : v2;
	      top->unsignedp = unsigned1 | unsigned2;
	      break;
	    case CPP_OPEN_PAREN:
	      if (op.op != CPP_CLOSE_PAREN)
		SYNTAX_ERROR ("missing ')' in expression");
	      op.value = v2;
	      op.unsignedp = unsigned2;
	      goto push_immediate;
	    case CPP_EOF:
	      /* Reducing this dummy operator indicates we've finished.  */
	      if (op.op == CPP_CLOSE_PAREN)
		SYNTAX_ERROR ("missing '(' in expression");
	      goto done;
	    }
	}

      /* Handle short-circuit evaluations.  */
      if (flags & SHORT_CIRCUIT)
	switch (op.op)
	  {
	  case CPP_OR_OR:    if (num_nonzero (top->value)) skip_evaluation++; break;
	  case CPP_AND_AND:
	  case CPP_QUERY:    if (!num_nonzero (top->value)) skip_evaluation++; break;
	  case CPP_COLON:
	    if (num_nonzero (top[-1].value)) /* Was '?' condition true?  */
	      skip_evaluation++;
	    else
	      skip_evaluation--;
	  default:
	    break;
	  }

    skip_reduction:
      /* Check we have a left operand iff we need one.  */
      if (flags & NO_L_OPERAND)
	{
	  if (top->flags & HAVE_VALUE)
	    SYNTAX_ERROR2 ("missing binary operator before '%s'",
			   op_as_text (pfile, op.op));
	}
      else
	{
	  if (!(top->flags & HAVE_VALUE))
	    SYNTAX_ERROR2 ("operator '%s' has no left operand",
			   op_as_text (pfile, op.op));
	}

      /* Check for and handle stack overflow.  */
      top++;
      if (top == limit)
	{
	  struct op *new_stack;
	  int old_size = (char *) limit - (char *) stack;
	  int new_size = 2 * old_size;
	  if (stack != init_stack)
	    new_stack = (struct op *) xrealloc (stack, new_size);
	  else
	    {
	      new_stack = (struct op *) xmalloc (new_size);
	      memcpy (new_stack, stack, old_size);
	    }
	  stack = new_stack;
	  top = (struct op *) ((char *) new_stack + old_size);
	  limit = (struct op *) ((char *) new_stack + new_size);
	}
      
      top->flags = flags;
      top->prio = prio & ~EXTRACT_PRIO(RIGHT_ASSOC);
      top->op = op.op;
      top->value = num_word_value (0);
      top->unsignedp = 0;
    }

 done:
  /* The controlling macro expression is only valid if we called lex 3
     times: <!> <defined expression> and <EOF>.  push_conditional ()
     checks that we are at top-of-file.  */
  if (pfile->mi_ind_cmacro && !(saw_leading_not && lex_count == 3))
    pfile->mi_ind_cmacro = 0;

  result = num_nonzero (top[1].value);

  if (top != stack)
    {
      cpp_error (pfile, DL_ICE, "unbalanced stack in #if");
      goto syntax_error;
    }
  else if (!(top[1].flags & HAVE_VALUE))
    {
      SYNTAX_ERROR ("#if with no expression");
    syntax_error:
      result = 0;  /* Return 0 on syntax error.  */
    }

  /* Free dynamic stack if we allocated one.  */
  if (stack != init_stack)
    free (stack);
  return result;
}

/* Output OP as text for diagnostics.  */
static const unsigned char *
op_as_text (pfile, op)
     cpp_reader *pfile;
     enum cpp_ttype op;
{
  cpp_token token;

  token.type = op;
  token.flags = 0;
  return cpp_token_as_text (pfile, &token);
}
