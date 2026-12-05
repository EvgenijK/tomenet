#ifndef SV_MESSAGE_COLOURS_H
#define SV_MESSAGE_COLOURS_H
/* SV-local colour-token vocabulary from common.c:color_char_to_attr and
 * common/defines.h. Values are the canonical semantic palette roles, including
 * animated roles; the rendering/effects owner chooses their current RGB.
 * No legacy renderer/global state is linked into message presentation. */
static inline int sv_message_colour(unsigned char token)
{
    switch(token) {
    case 'd':return 0; case 'w':return 1; case 's':return 2; case 'o':return 3;
    case 'r':return 4; case 'g':return 5; case 'b':return 6; case 'u':return 7;
    case 'D':return 8; case 'W':return 9; case 'v':return 10;case 'y':return 11;
    case 'R':return 12;case 'G':return 13;case 'B':return 14;case 'U':return 15;
    case 'm':return 16;case 'p':return 17;case 'f':return 18;case 'c':return 19;
    case 'a':return 20;case 'e':return 21;case 'C':return 22;case 'S':return 23;
    case 'H':return 24;case 'L':return 25;case 'A':return 26;case 'M':return 27;
    case 'I':return 28;case 'h':return 31;case 'P':return 32;case 'x':return 33;
    case 'n':return 34;case 'T':return 35;case 'q':return 36;case 'F':return 37;
    case 'V':return 38;case 't':return 39;case 'E':return 40;case 'N':return 41;
    case 'Q':return 42;case 'Y':return 43;case 'i':return 44;case 'l':return 45;
    case 'O':return 46;case 'k':return 47;case 'K':return 48;case 'j':return 49;
    case 'J':return 50;case 'X':return 51;case 'z':return 52;case '2':return 53;
    case '3':return 54;case 'Z':return 55;case '0':return 57;case '1':return 58;
    case '4':return 59;case '5':return 60;case '6':return 61;case '7':return 62;
    case '8':return 63;case '9':return 95;default:return -1;
    }
}
#endif
