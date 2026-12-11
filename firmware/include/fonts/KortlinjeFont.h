#pragma once

#include "modules/FontModule.h"

#include <array>

class KortlinjeFont final : public FontModule
{
private:
    // U+0021 ! EXCLAMATION MARK
    static constexpr std::array<uint8_t, 9U> exclamationMark{
        0b11U,
        0b11U,
        0b11U,
        0b11U,
        0b11U,
        0b11U,
        0b11U,
        0b00U,
        0b11U,
    };
    // U+0022 " QUOTATION MARK
    static constexpr std::array<uint8_t, 3U> quotationMark{
        0b11011U,
        0b11011U,
        0b11011U,
    };
    // U+0023 # NUMBER SIGN
    static constexpr std::array<uint8_t, 9U> numberSign{
        0b01100110U,
        0b01100110U,
        0b11111111U,
        0b01100110U,
        0b01100110U,
        0b01100110U,
        0b11111111U,
        0b01100110U,
        0b01100110U,
    };
    // U+0025 % PERCENT SIGN
    static constexpr std::array<uint16_t, 9U> percentSign{
        0b011100001U,
        0b010100010U,
        0b011100100U,
        0b000001000U,
        0b000010000U,
        0b000100000U,
        0b001001110U,
        0b010001010U,
        0b100001110U,
    };
    // U+0027 ' APOSTROPHE
    static constexpr std::array<uint8_t, 3U> apostrophe{
        0b11U,
        0b11U,
        0b11U,
    };
    // U+0028 ( LEFT PARENTHESIS
    static constexpr std::array<uint8_t, 9U> leftParenthesis{
        0b0011U,
        0b0110U,
        0b1100U,
        0b1100U,
        0b1100U,
        0b1100U,
        0b1100U,
        0b0110U,
        0b0011U,
    };
    // U+0029 ) RIGHT PARENTHESIS
    static constexpr std::array<uint8_t, 9U> rightParenthesis{
        0b1100U,
        0b0110U,
        0b0011U,
        0b0011U,
        0b0011U,
        0b0011U,
        0b0011U,
        0b0110U,
        0b1100U,
    };
    // U+002B + PLUS SIGN
    static constexpr std::array<uint8_t, 5U> plusSign{
        0b001100U,
        0b001100U,
        0b111111U,
        0b001100U,
        0b001100U,
    };
    // U+002C , COMMA
    static constexpr std::array<uint8_t, 3U> comma{
        0b011U,
        0b011U,
        0b110U,
    };
    // U+002D - HYPHEN-MINUS
    static constexpr std::array<uint8_t, 1U> hyphenMinus{
        0b11111U,
    };
    // U+002E . FULL STOP
    static constexpr std::array<uint8_t, 2U> fullStop{
        0b11U,
        0b11U,
    };
    // U+002F / SOLIDUS
    static constexpr std::array<uint8_t, 9U> solidus{
        0b000011U,
        0b000011U,
        0b000110U,
        0b000110U,
        0b001100U,
        0b011000U,
        0b011000U,
        0b110000U,
        0b110000U,
    };
    // U+003B ; SEMICOLON
    static constexpr std::array<uint8_t, 8U> semicolon{
        0b011U,
        0b011U,
        0b000U,
        0b000U,
        0b000U,
        0b011U,
        0b011U,
        0b110U,
    };
    // U+003C < LESS-THAN SIGN
    static constexpr std::array<uint8_t, 7U> lessThanSign{
        0b00011U,
        0b00110U,
        0b01100U,
        0b11000U,
        0b01100U,
        0b00110U,
        0b00011U,
    };
    // U+003D = EQUALS SIGN
    static constexpr std::array<uint8_t, 3U> equalsSign{
        0b11111U,
        0b00000U,
        0b11111U,
    };
    // U+003E > GREATER-THAN SIGN
    static constexpr std::array<uint8_t, 7U> greaterThanSign{
        0b11000U,
        0b01100U,
        0b00110U,
        0b00011U,
        0b00110U,
        0b01100U,
        0b11000U,
    };
    // U+003F ? QUESTION MARK
    static constexpr std::array<uint8_t, 9U> questionMark{
        0b0111110U,
        0b1100011U,
        0b1100011U,
        0b0000110U,
        0b0001100U,
        0b0001100U,
        0b0001100U,
        0b0000000U,
        0b0001100U,
    };
    static constexpr std::array<std::array<uint8_t, 9U>, 26U> latinCapitalLetterA_latinCapitalLetterZ{{
        // U+0041 A LATIN CAPITAL LETTER A
        {
            0b0111110U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1111111U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
        },
        // U+0042 B LATIN CAPITAL LETTER B
        {
            0b1111110U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1111110U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1111110U,
        },
        // U+0043 C LATIN CAPITAL LETTER C
        {
            0b0111110U,
            0b1100011U,
            0b1100011U,
            0b1100000U,
            0b1100000U,
            0b1100000U,
            0b1100011U,
            0b1100011U,
            0b0111110U,
        },
        // U+0044 D LATIN CAPITAL LETTER D
        {
            0b1111110U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1111110U,
        },
        // U+0045 E LATIN CAPITAL LETTER E
        {
            0b1111111U,
            0b1100000U,
            0b1100000U,
            0b1100000U,
            0b1111111U,
            0b1100000U,
            0b1100000U,
            0b1100000U,
            0b1111111U,
        },
        // U+0046 F LATIN CAPITAL LETTER F
        {
            0b1111111U,
            0b1100000U,
            0b1100000U,
            0b1100000U,
            0b1111110U,
            0b1100000U,
            0b1100000U,
            0b1100000U,
            0b1100000U,
        },
        // U+0047 G LATIN CAPITAL LETTER G
        {
            0b0011110U,
            0b1100011U,
            0b1100011U,
            0b1100000U,
            0b1100000U,
            0b1100111U,
            0b1100011U,
            0b1100011U,
            0b0011110U,
        },
        // U+0048 H LATIN CAPITAL LETTER H
        {
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1111111U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
        },
        // U+0049 I LATIN CAPITAL LETTER I
        {
            0b111111U,
            0b001100U,
            0b001100U,
            0b001100U,
            0b001100U,
            0b001100U,
            0b001100U,
            0b001100U,
            0b111111U,
        },
        // U+004A J LATIN CAPITAL LETTER J
        {
            0b0001111U,
            0b0000110U,
            0b0000110U,
            0b0000110U,
            0b0000110U,
            0b0000110U,
            0b1100110U,
            0b1100110U,
            0b0111100U,
        },
        // U+004B K LATIN CAPITAL LETTER K
        {
            0b1100011U,
            0b1100011U,
            0b1100110U,
            0b1101100U,
            0b1111000U,
            0b1101100U,
            0b1100110U,
            0b1100011U,
            0b1100011U,
        },
        // U+004C L LATIN CAPITAL LETTER L
        {
            0b1100000U,
            0b1100000U,
            0b1100000U,
            0b1100000U,
            0b1100000U,
            0b1100000U,
            0b1100000U,
            0b1100000U,
            0b1111111U,
        },
        // U+004D M LATIN CAPITAL LETTER M
        {
            0b1100011U,
            0b1110111U,
            0b1111111U,
            0b1101011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
        },
        // U+004E N LATIN CAPITAL LETTER N
        {
            0b1100011U,
            0b1110011U,
            0b1110011U,
            0b1111011U,
            0b1101011U,
            0b1101111U,
            0b1100111U,
            0b1100111U,
            0b1100011U,
        },
        // U+004F O LATIN CAPITAL LETTER O
        {
            0b0111110U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b0111110U,
        },
        // U+0050 P LATIN CAPITAL LETTER P
        {
            0b1111110U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1111110U,
            0b1100000U,
            0b1100000U,
            0b1100000U,
        },
        // U+0051 Q LATIN CAPITAL LETTER Q
        {
            0b0111110U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1101011U,
            0b1100110U,
            0b0111101U,
        },
        // U+0052 R LATIN CAPITAL LETTER R
        {
            0b1111110U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1111110U,
            0b1111000U,
            0b1101100U,
            0b1100110U,
            0b1100011U,
        },
        // U+0053 S LATIN CAPITAL LETTER S
        {
            0b0111110U,
            0b1100011U,
            0b1100011U,
            0b1100000U,
            0b0111110U,
            0b0000011U,
            0b1100011U,
            0b1100011U,
            0b0111110U,
        },
        // U+0054 T LATIN CAPITAL LETTER T
        {
            0b111111U,
            0b001100U,
            0b001100U,
            0b001100U,
            0b001100U,
            0b001100U,
            0b001100U,
            0b001100U,
            0b001100U,
        },
        // U+0055 U LATIN CAPITAL LETTER U
        {
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b0111110U,
        },
        // U+0056 V LATIN CAPITAL LETTER V
        {
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b0110110U,
            0b0011100U,
            0b0001000U,
        },
        // U+0057 W LATIN CAPITAL LETTER W
        {
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1101011U,
            0b1111111U,
            0b1110111U,
            0b1100011U,
        },
        // U+0058 X LATIN CAPITAL LETTER X
        {
            0b1100011U,
            0b1100011U,
            0b0110110U,
            0b0110110U,
            0b0011100U,
            0b0110110U,
            0b0110110U,
            0b1100011U,
            0b1100011U,
        },
        // U+0059 Y LATIN CAPITAL LETTER Y
        {
            0b110011U,
            0b110011U,
            0b110011U,
            0b110011U,
            0b110011U,
            0b011110U,
            0b001100U,
            0b001100U,
            0b001100U,
        },
        // U+005A Z LATIN CAPITAL LETTER Z
        {
            0b1111111U,
            0b0000011U,
            0b0000110U,
            0b0001100U,
            0b0011100U,
            0b0011000U,
            0b0110000U,
            0b1100000U,
            0b1111111U,
        },
    }};
    // U+005B [ LEFT SQUARE BRACKET
    static constexpr std::array<uint8_t, 9U> leftSquareBracket{
        0b1111U,
        0b1100U,
        0b1100U,
        0b1100U,
        0b1100U,
        0b1100U,
        0b1100U,
        0b1100U,
        0b1111U,
    };
    // U+005C \ REVERSE SOLIDUS
    static constexpr std::array<uint8_t, 9U> reverseSolidus{
        0b110000U,
        0b110000U,
        0b011000U,
        0b011000U,
        0b001100U,
        0b000110U,
        0b000110U,
        0b000011U,
        0b000011U,
    };
    // U+005D ] RIGHT SQUARE BRACKET
    static constexpr std::array<uint8_t, 9U> rightSquareBracket{
        0b1111U,
        0b0011U,
        0b0011U,
        0b0011U,
        0b0011U,
        0b0011U,
        0b0011U,
        0b0011U,
        0b1111U,
    };
    // U+005F _ LOW LINE
    static constexpr std::array<uint8_t, 1U> lowLine{
        0b1111111U,
    };
    // U+0065 e LATIN SMALL LETTER E
    static constexpr std::array<uint8_t, 8U> latinSmallLetterE{
        0b00111100U,
        0b01100110U,
        0b11000011U,
        0b11111111U,
        0b11000000U,
        0b11000000U,
        0b01100011U,
        0b00111110U,
    };
    // U+006A j LATIN SMALL LETTER J
    static constexpr std::array<uint8_t, 9U> latinSmallLetterJ{
        0b000011U,
        0b000000U,
        0b000011U,
        0b000011U,
        0b000011U,
        0b000011U,
        0b110011U,
        0b110011U,
        0b011110U,
    };
    // U+007C | VERTICAL LINE
    static constexpr std::array<uint8_t, 9U> verticalLine{
        0b11U,
        0b11U,
        0b11U,
        0b11U,
        0b11U,
        0b11U,
        0b11U,
        0b11U,
        0b11U,
    };
    // U+00A1 ¡ INVERTED EXCLAMATION MARK
    static constexpr std::array<uint8_t, 9U> invertedExclamationMark{
        0b11U,
        0b00U,
        0b11U,
        0b11U,
        0b11U,
        0b11U,
        0b11U,
        0b11U,
        0b11U,
    };
    // U+00A3 £ POUND SIGN
    static constexpr std::array<uint8_t, 9U> poundSign{
        0b0011111U,
        0b0110011U,
        0b0110000U,
        0b0110000U,
        0b1111110U,
        0b0110000U,
        0b0110000U,
        0b0110000U,
        0b1111111U,
    };
    // U+00A5 ¥ YEN SIGN
    static constexpr std::array<uint8_t, 9U> yenSign{
        0b110011U,
        0b110011U,
        0b110011U,
        0b110011U,
        0b011110U,
        0b111111U,
        0b001100U,
        0b111111U,
        0b001100U,
    };
    // U+00B0 ° DEGREE SIGN
    static constexpr std::array<uint8_t, 2U> degreeSign{
        0b11U,
        0b11U,
    };
    // U+00B1 ± PLUS-MINUS SIGN
    static constexpr std::array<uint8_t, 7U> plusMinusSign{
        0b001100U,
        0b001100U,
        0b111111U,
        0b001100U,
        0b001100U,
        0b000000U,
        0b111111U,
    };
    // U+00BF ¿ INVERTED QUESTION MARK
    static constexpr std::array<uint8_t, 9U> invertedQuestionMark{
        0b0011000U,
        0b0000000U,
        0b0011000U,
        0b0011000U,
        0b0011000U,
        0b0110000U,
        0b1100011U,
        0b1100011U,
        0b0111110U,
    };
    // U+00C4 Ä LATIN CAPITAL LETTER A WITH DIAERESIS
    static constexpr std::array<uint8_t, 9U> latinCapitalLetterAWithDiaeresis{
        0b0110110U,
        0b0000000U,
        0b0111110U,
        0b1100011U,
        0b1100011U,
        0b1111111U,
        0b1100011U,
        0b1100011U,
        0b1100011U,
    };
    // U+00C5 Å LATIN CAPITAL LETTER A WITH RING ABOVE
    static constexpr std::array<uint8_t, 9U> latinCapitalLetterAWithRingAbove{
        0b0011100U,
        0b0010100U,
        0b0111110U,
        0b1100011U,
        0b1100011U,
        0b1111111U,
        0b1100011U,
        0b1100011U,
        0b1100011U,
    };
    // U+00C6 Æ LATIN CAPITAL LETTER AE
    static constexpr std::array<uint16_t, 9U> latinCapitalLetterAe{
        0b01111111111U,
        0b11000110000U,
        0b11000110000U,
        0b11000110000U,
        0b11111111111U,
        0b11000110000U,
        0b11000110000U,
        0b11000110000U,
        0b11000111111U,
    };
    // U+00CB Ë LATIN CAPITAL LETTER E WITH DIAERESIS
    static constexpr std::array<uint8_t, 9U> latinCapitalLetterEWithDiaeresis{
        0b0110110U,
        0b0000000U,
        0b1111111U,
        0b1100000U,
        0b1100000U,
        0b1111111U,
        0b1100000U,
        0b1100000U,
        0b1111111U,
    };
    // U+00CF Ï LATIN CAPITAL LETTER I WITH DIAERESIS
    static constexpr std::array<uint8_t, 9U> latinCapitalLetterIWithDiaeresis{
        0b110011U,
        0b000000U,
        0b111111U,
        0b001100U,
        0b001100U,
        0b001100U,
        0b001100U,
        0b001100U,
        0b111111U,
    };
    // U+00D0 Ð LATIN CAPITAL LETTER ETH
    static constexpr std::array<uint8_t, 9U> latinCapitalLetterEth{
        0b01111110U,
        0b01100011U,
        0b01100011U,
        0b01100011U,
        0b11111011U,
        0b01100011U,
        0b01100011U,
        0b01100011U,
        0b01111110U,
    };
    // U+00D6 Ö LATIN CAPITAL LETTER O WITH DIAERESIS
    static constexpr std::array<uint8_t, 9U> latinCapitalLetterOWithDiaeresis{
        0b0110110U,
        0b0000000U,
        0b0111110U,
        0b1100011U,
        0b1100011U,
        0b1100011U,
        0b1100011U,
        0b1100011U,
        0b0111110U,
    };
    // U+00D7 × MULTIPLICATION SIGN
    static constexpr std::array<uint8_t, 5U> multiplicationSign{
        0b1100011U,
        0b0110110U,
        0b0011100U,
        0b0110110U,
        0b1100011U,
    };
    // U+00D8 Ø LATIN CAPITAL LETTER O WITH STROKE
    static constexpr std::array<uint16_t, 9U> latinCapitalLetterOWithStroke{
        0b001111101U,
        0b011000110U,
        0b011000110U,
        0b011001110U,
        0b011010110U,
        0b011100110U,
        0b011000110U,
        0b011000110U,
        0b101111100U,
    };
    // U+00DC Ü LATIN CAPITAL LETTER U WITH DIAERESIS
    static constexpr std::array<uint8_t, 9U> latinCapitalLetterUWithDiaeresis{
        0b0110110U,
        0b0000000U,
        0b1100011U,
        0b1100011U,
        0b1100011U,
        0b1100011U,
        0b1100011U,
        0b1100011U,
        0b0111110U,
    };
    // U+00DE Þ LATIN CAPITAL LETTER THORN
    static constexpr std::array<uint8_t, 9U> latinCapitalLetterThorn{
        0b1100000U,
        0b1111110U,
        0b1100011U,
        0b1100011U,
        0b1100011U,
        0b1100011U,
        0b1111110U,
        0b1100000U,
        0b1100000U,
    };
    // U+00DF ß LATIN SMALL LETTER SHARP S
    static constexpr std::array<uint8_t, 9U> latinSmallLetterSharpS{
        0b0111110U,
        0b1100011U,
        0b1100011U,
        0b1100011U,
        0b1101110U,
        0b1100011U,
        0b1100011U,
        0b1100011U,
        0b1101110U,
    };
    // U+00F7 ÷ DIVISION SIGN
    static constexpr std::array<uint8_t, 5U> divisionSign{
        0b001100U,
        0b000000U,
        0b111111U,
        0b000000U,
        0b001100U,
    };
    // U+0152 Œ LATIN CAPITAL LIGATURE OE
    static constexpr std::array<uint16_t, 9U> latinCapitalLigatureOe{
        0b01111111111U,
        0b11000110000U,
        0b11000110000U,
        0b11000110000U,
        0b11000111111U,
        0b11000110000U,
        0b11000110000U,
        0b11000110000U,
        0b01111111111U,
    };
    // U+0178 Ÿ LATIN CAPITAL LETTER Y WITH DIAERESIS
    static constexpr std::array<uint8_t, 9U> latinCapitalLetterYWithDiaeresis{
        0b110011U,
        0b000000U,
        0b110011U,
        0b110011U,
        0b110011U,
        0b011110U,
        0b001100U,
        0b001100U,
        0b001100U,
    };
    // U+2014 — EM DASH
    static constexpr std::array<uint8_t, 1U> emDash{
        0b1111111U,
    };
    // U+2026 … HORIZONTAL ELLIPSIS
    static constexpr std::array<uint8_t, 2U> horizontalEllipsis{
        0b11011011U,
        0b11011011U,
    };
    // U+20AC € EURO SIGN
    static constexpr std::array<uint8_t, 9U> euroSign{
        0b00111110U,
        0b01100011U,
        0b01100011U,
        0b11111100U,
        0b01100000U,
        0b11111100U,
        0b01100011U,
        0b01100011U,
        0b00111110U,
    };
    // U+2190 ← LEFTWARDS ARROW
    static constexpr std::array<uint8_t, 5U> leftwardsArrow{
        0b0010000U,
        0b0110000U,
        0b1111111U,
        0b0110000U,
        0b0010000U,
    };
    // U+2191 ↑ UPWARDS ARROW
    static constexpr std::array<uint8_t, 7U> upwardsArrow{
        0b001100U,
        0b011110U,
        0b111111U,
        0b001100U,
        0b001100U,
        0b001100U,
        0b001100U,
    };
    // U+2192 → RIGHTWARDS ARROW
    static constexpr std::array<uint8_t, 5U> rightwardsArrow{
        0b0000100U,
        0b0000110U,
        0b1111111U,
        0b0000110U,
        0b0000100U,
    };
    // U+2193 ↓ DOWNWARDS ARROW
    static constexpr std::array<uint8_t, 7U> downwardsArrow{
        0b001100U,
        0b001100U,
        0b001100U,
        0b001100U,
        0b111111U,
        0b011110U,
        0b001100U,
    };
    // U+2665 ♥ BLACK HEART SUIT
    static constexpr std::array<uint16_t, 9U> blackHeartSuit{
        0b00110001100U,
        0b01111011110U,
        0b11111111111U,
        0b11111111111U,
        0b01111111110U,
        0b00111111100U,
        0b00011111000U,
        0b00001110000U,
        0b00000100000U,
    };
    // U+1F504 🔄 ANTICLOCKWISE DOWNWARDS AND UPWARDS OPEN CIRCLE ARROWS
    static constexpr std::array<uint16_t, 9U> anticlockwiseDownwardsAndUpwardsOpenCircleArrows{
        0b0000100000000000U,
        0b1001000000000000U,
        0b1011111111111111U,
        0b1001000000000001U,
        0b1000100000010001U,
        0b1000000000001001U,
        0b1111111111111101U,
        0b0000000000001001U,
        0b0000000000010000U,
    };

public:
    static constexpr std::string_view name{"Kortlinje"};

    static constexpr std::array<std::array<uint8_t, 9U>, 10U> digitZero_digitNine{{
        {
            // U+0030 0 DIGIT ZERO
            0b0111110U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b0111110U,
        },
        {
            // U+0031 1 DIGIT ONE
            0b001100U,
            0b011100U,
            0b111100U,
            0b001100U,
            0b001100U,
            0b001100U,
            0b001100U,
            0b001100U,
            0b111111U,
        },
        {
            // U+0032 2 DIGIT TWO
            0b0111110U,
            0b1100011U,
            0b1100011U,
            0b0000110U,
            0b0001100U,
            0b0001100U,
            0b0011000U,
            0b0110000U,
            0b1111111U,
        },
        {
            // U+0033 3 DIGIT THREE
            0b0111110U,
            0b1100011U,
            0b1100011U,
            0b0000011U,
            0b0001110U,
            0b0000011U,
            0b1100011U,
            0b1100011U,
            0b0111110U,
        },
        {
            // U+0034 4 DIGIT FOUR
            0b0000110U,
            0b0001110U,
            0b0011110U,
            0b0110110U,
            0b1100110U,
            0b1100110U,
            0b1111111U,
            0b0000110U,
            0b0000110U,
        },
        {
            // U+0035 5 DIGIT FIVE
            0b1111111U,
            0b1100000U,
            0b1100000U,
            0b1100000U,
            0b1111110U,
            0b0000011U,
            0b0000011U,
            0b0000011U,
            0b1111110U,
        },
        {
            // U+0036 6 DIGIT SIX
            0b0111110U,
            0b1100011U,
            0b1100011U,
            0b1100000U,
            0b1111110U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b0111110U,
        },
        {
            // U+0037 7 DIGIT SEVEN
            0b1111111U,
            0b0000011U,
            0b0000011U,
            0b0000011U,
            0b0000110U,
            0b0000110U,
            0b0001100U,
            0b0001100U,
            0b0001100U,
        },
        {
            // U+0038 8 DIGIT EIGHT
            0b0111110U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b0111110U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b0111110U,
        },
        {
            // U+0039 9 DIGIT NINE
            0b0111110U,
            0b1100011U,
            0b1100011U,
            0b1100011U,
            0b0111111U,
            0b0000011U,
            0b1100011U,
            0b1100011U,
            0b0111110U,
        },
    }};
    // U+003A : COLON
    static constexpr std::array<uint8_t, 7U> colon{
        0b11U,
        0b11U,
        0b00U,
        0b00U,
        0b00U,
        0b11U,
        0b11U,
    };

    explicit KortlinjeFont() : FontModule(name) {};

    [[nodiscard]] FontModule::Symbol getChar(char32_t character) const override;
};
