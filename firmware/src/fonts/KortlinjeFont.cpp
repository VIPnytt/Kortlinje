#include "fonts/KortlinjeFont.h"

FontModule::Symbol KortlinjeFont::getChar(char32_t character) const
{
    if (character >= '0' && character <= '9')
    {
        // U+0030-U+0039
        return toSymbol(digitZero_digitNine[character - '0']);
    }
    if (character >= 'A' && character <= 'Z')
    {
        // U+0041-U+005A
        return toSymbol(latinCapitalLetterA_latinCapitalLetterZ[character - 'A']);
    }
    if (character >= 'a' && character <= 'z' && character != 'e' && character != 'j')
    {
        // U+0061-U+007A (excluding dedicated lowercase 'e' and 'j')
        return toSymbol(latinCapitalLetterA_latinCapitalLetterZ[character - 'a']);
    }
    switch (character)
    {
    case ' ':       // U+0020 SPACE
    case U'\u00A0': // U+00A0 NO-BREAK SPACE
        return whitespace(3U);
    case '!': // U+0021 EXCLAMATION MARK
        return toSymbol(exclamationMark);
    case '"':  // U+0022 QUOTATION MARK
    case U'“': // U+201C LEFT DOUBLE QUOTATION MARK
    case U'”': // U+201D RIGHT DOUBLE QUOTATION MARK
        return toSymbol(quotationMark, 6U);
    case '#': // U+0023 NUMBER SIGN
        return toSymbol(numberSign);
    case '%': // U+0025 PERCENT SIGN
        return toSymbol(percentSign);
    case '\'': // U+0027 APOSTROPHE
    case U'‘': // U+2018 LEFT SINGLE QUOTATION MARK
    case U'’': // U+2019 RIGHT SINGLE QUOTATION MARK
        return toSymbol(apostrophe, 6U);
    case '(': // U+0028 LEFT PARENTHESIS
        return toSymbol(leftParenthesis);
    case ')': // U+0029 RIGHT PARENTHESIS
        return toSymbol(rightParenthesis);
    case '+': // U+002B PLUS SIGN
        return toSymbol(plusSign, 2U);
    case ',': // U+002C COMMA
        return toSymbol(comma);
    case '-':       // U+002D HYPHEN-MINUS
    case U'\u2010': // U+2010 HYPHEN
    case U'\u2011': // U+2011 NON-BREAKING HYPHEN
    case U'–':      // U+2013 EN DASH
    case U'−':      // U+2212 MINUS SIGN
        return toSymbol(hyphenMinus, 4U);
    case '.': // U+002E FULL STOP
        return toSymbol(fullStop);
    case '/': // U+002F SOLIDUS
        return toSymbol(solidus);
    case ':': // U+003A COLON
        return toSymbol(colon, 1U);
    case ';': // U+003B SEMICOLON
        return toSymbol(semicolon);
    case '<': // U+003C LESS-THAN SIGN
        return toSymbol(lessThanSign, 1U);
    case '=': // U+003D EQUALS SIGN
        return toSymbol(equalsSign, 3U);
    case '>': // U+003E GREATER-THAN SIGN
        return toSymbol(greaterThanSign, 1U);
    case '?': // U+003F QUESTION MARK
        return toSymbol(questionMark);
    case '[': // U+005B LEFT SQUARE BRACKET
        return toSymbol(leftSquareBracket);
    case '\\': // U+005C REVERSE SOLIDUS
        return toSymbol(reverseSolidus);
    case ']': // U+005D RIGHT SQUARE BRACKET
        return toSymbol(rightSquareBracket);
    case '_': // U+005F LOW LINE
        return toSymbol(lowLine);
    case 'e': // U+0065 LATIN SMALL LETTER E
        return toSymbol(latinSmallLetterE);
    case 'j': // U+006A LATIN SMALL LETTER J
        return toSymbol(latinSmallLetterJ);
    case '|': // U+007C VERTICAL LINE
        return toSymbol(verticalLine);
    case U'¡': // U+00A1 INVERTED EXCLAMATION MARK
        return toSymbol(invertedExclamationMark);
    case U'£': // U+00A3 POUND SIGN
        return toSymbol(poundSign);
    case U'¥': // U+00A5 YEN SIGN
        return toSymbol(yenSign);
    case U'°': // U+00B0 DEGREE SIGN
        return toSymbol(degreeSign, 7U);
    case U'±': // U+00B1 PLUS-MINUS SIGN
        return toSymbol(plusMinusSign, 1U);
    case U'·': // U+00B7 MIDDLE DOT
    case U'•': // U+2022 BULLET
        return toSymbol(fullStop, 3U);
    case U'¿': // U+00BF INVERTED QUESTION MARK
        return toSymbol(invertedQuestionMark);
    case U'Ä': // U+00C4 LATIN CAPITAL LETTER A WITH DIAERESIS
    case U'ä': // U+00E4 LATIN SMALL LETTER A WITH DIAERESIS
        return toSymbol(latinCapitalLetterAWithDiaeresis);
    case U'Å': // U+00C5 LATIN CAPITAL LETTER A WITH RING ABOVE
    case U'å': // U+00E5 LATIN SMALL LETTER A WITH RING ABOVE
        return toSymbol(latinCapitalLetterAWithRingAbove);
    case U'Æ': // U+00C6 LATIN CAPITAL LETTER AE
    case U'æ': // U+00E6 LATIN SMALL LETTER AE
        return toSymbol(latinCapitalLetterAe);
    case U'Ë': // U+00CB LATIN CAPITAL LETTER E WITH DIAERESIS
    case U'ë': // U+00EB LATIN SMALL LETTER E WITH DIAERESIS
        return toSymbol(latinCapitalLetterEWithDiaeresis);
    case U'Ï': // U+00CF LATIN CAPITAL LETTER I WITH DIAERESIS
    case U'ï': // U+00EF LATIN SMALL LETTER I WITH DIAERESIS
        return toSymbol(latinCapitalLetterIWithDiaeresis);
    case U'Ð': // U+00D0 LATIN CAPITAL LETTER ETH
    case U'ð': // U+00F0 LATIN SMALL LETTER ETH
        return toSymbol(latinCapitalLetterEth);
    case U'Ö': // U+00D6 LATIN CAPITAL LETTER O WITH DIAERESIS
    case U'ö': // U+00F6 LATIN SMALL LETTER O WITH DIAERESIS
        return toSymbol(latinCapitalLetterOWithDiaeresis);
    case U'×': // U+00D7 MULTIPLICATION SIGN
        return toSymbol(multiplicationSign, 2U);
    case U'Ø': // U+00D8 LATIN CAPITAL LETTER O WITH STROKE
    case U'ø': // U+00F8 LATIN SMALL LETTER O WITH STROKE
        return toSymbol(latinCapitalLetterOWithStroke);
    case U'Ü': // U+00DC LATIN CAPITAL LETTER U WITH DIAERESIS
    case U'ü': // U+00FC LATIN SMALL LETTER U WITH DIAERESIS
        return toSymbol(latinCapitalLetterUWithDiaeresis);
    case U'Þ': // U+00DE LATIN CAPITAL LETTER THORN
    case U'þ': // U+00FE LATIN SMALL LETTER THORN
        return toSymbol(latinCapitalLetterThorn);
    case U'ß': // U+00DF LATIN SMALL LETTER SHARP S
    case U'ẞ': // U+1E9E LATIN CAPITAL LETTER SHARP S
        return toSymbol(latinSmallLetterSharpS);
    case U'÷': // U+00F7 DIVISION SIGN
        return toSymbol(divisionSign, 2U);
    case U'Œ': // U+0152 LATIN CAPITAL LIGATURE OE
    case U'œ': // U+0153 LATIN SMALL LIGATURE OE
        return toSymbol(latinCapitalLigatureOe);
    case U'Ÿ': // U+0178 LATIN CAPITAL LETTER Y WITH DIAERESIS
    case U'ÿ': // U+00FF LATIN SMALL LETTER Y WITH DIAERESIS
        return toSymbol(latinCapitalLetterYWithDiaeresis);
    case U'—': // U+2014 EM DASH
        return toSymbol(emDash, 4U);
    case U'…': // U+2026 HORIZONTAL ELLIPSIS
        return toSymbol(horizontalEllipsis);
    case U'€': // U+20AC EURO SIGN
        return toSymbol(euroSign);
    case U'←': // U+2190 LEFTWARDS ARROW
        return toSymbol(leftwardsArrow, 2U);
    case U'↑': // U+2191 UPWARDS ARROW
        return toSymbol(upwardsArrow, 1U);
    case U'→': // U+2192 RIGHTWARDS ARROW
        return toSymbol(rightwardsArrow, 2U);
    case U'↓': // U+2193 DOWNWARDS ARROW
        return toSymbol(downwardsArrow, 1U);
    case U'♥': // U+2665 BLACK HEART SUIT
        return toSymbol(blackHeartSuit);
    case U'🔄': // U+1F504 ANTICLOCKWISE DOWNWARDS AND UPWARDS OPEN CIRCLE ARROWS
        return toSymbol(anticlockwiseDownwardsAndUpwardsOpenCircleArrows);
    default:
        return {};
    }
}
