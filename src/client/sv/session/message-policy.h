#ifndef SV_MESSAGE_POLICY_H
#define SV_MESSAGE_POLICY_H
#include <stdbool.h>
#include <string.h>
/* SV-local baseline roman_suffix validation, isolated from common.c's broad
 * engine dependencies. Message highlighting accepts the same optional suffix. */
static inline char *sv_message_roman_suffix(char* cname, int *arabic_ptr) {
	char *p, *p0;
	int arabic = 0, rome_prev = 0, maybe_prefix_val;
	bool maybe_prefix = false;

	/* Not long enough to contain roman number? */
	if (strlen(cname) < 3) return(NULL);
	/* No separator between name and number? */
	if (!strchr(cname, ' ')) return(NULL);

	/* Locate begin of the roman number */
	p = cname + strlen(cname) - 1;
	while (*p != ' ') p--;
	p0 = p + 1;

	/* Extract and validate roman number */
	while (*(++p)) {
		switch (*p) {
		case 'I':
			if (arabic % 5 >= 3) return(NULL); //this digit may never occur more than 3 times in a row

			if (maybe_prefix) arabic += rome_prev; //prefix was not a prefix but a normal digit ('I' cannot get a prefix)
			if (arabic % 5 == 0) {
				maybe_prefix = true;
				maybe_prefix_val = 1;
			} else {
				arabic++;
				maybe_prefix = false;
			}
			rome_prev = 1;
			break;
		case 'V':
			if (rome_prev) {
				if (rome_prev == 5) return(NULL); //this specific digit is never allowed to repeat
				if (rome_prev < 5 && !maybe_prefix) return(NULL); //smaller digits before us are only allowed if they can be a subtractive prefix to us
			}

			if (maybe_prefix) { //was prefix a prefix or a normal digit?
				if (rome_prev == 1) arabic--;
				else arabic += rome_prev;
			}
			arabic += 5;
			maybe_prefix = false;
			rome_prev = 5;
			break;
		case 'X':
			if (arabic % 50 >= 30) return(NULL); //this digit may never occur more than 3 times in a row
			if (rome_prev) {
				if (rome_prev < 10 && !maybe_prefix) return(NULL); //smaller digits before us are only allowed if they can be a subtractive prefix to us
			}

			if (maybe_prefix) { //was prefix a prefix or a normal digit?
				if (rome_prev == 1) arabic--;
				else arabic += rome_prev;
			}
			if (arabic % 50 == 0) {
				maybe_prefix = true;
				maybe_prefix_val = 10;
			} else {
				arabic += 10;
				maybe_prefix = false;
			}
			rome_prev = 10;
			break;
		case 'L':
			if (rome_prev) {
				if (rome_prev == 50) return(NULL); //this specific digit is never allowed to repeat
				if (rome_prev < 50 && !maybe_prefix) return(NULL); //smaller digits before us are only allowed if they can be a subtractive prefix to us
				if (rome_prev < 10) return(NULL); //catch previous digits that can be prefix but are too small to work as prefix for the current digit
			}

			if (maybe_prefix) { //was prefix a prefix or a normal digit?
				if (rome_prev == 10) arabic -= 10;
				else arabic += rome_prev;
			}
			arabic += 50;
			maybe_prefix = false;
			rome_prev = 50;
			break;
		case 'C':
			if (arabic % 500 >= 300) return(NULL); //this digit may never occur more than 3 times in a row
			if (rome_prev) {
				if (rome_prev < 100 && !maybe_prefix) return(NULL); //smaller digits before us are only allowed if they can be a subtractive prefix to us
				if (rome_prev < 10) return(NULL); //catch previous digits that can be prefix but are too small to work as prefix for the current digit
			}

			if (maybe_prefix) { //was prefix a prefix or a normal digit?
				if (rome_prev == 10) arabic -= 10;
				else arabic += rome_prev;
			}
			if (arabic % 500 == 0) {
				maybe_prefix = true;
				maybe_prefix_val = 100;
			} else {
				arabic += 100;
				maybe_prefix = false;
			}
			rome_prev = 100;
			break;
		case 'D':
			if (rome_prev) {
				if (rome_prev == 500) return(NULL); //this specific digit is never allowed to repeat
				if (rome_prev < 500 && !maybe_prefix) return(NULL); //smaller digits before us are only allowed if they can be a subtractive prefix to us
				if (rome_prev < 100) return(NULL); //catch previous digits that can be prefix but are too small to work as prefix for the current digit
			}

			if (maybe_prefix) { //was prefix a prefix or a normal digit?
				if (rome_prev == 100) arabic -= 100;
				else arabic += rome_prev;
			}
			arabic += 500;
			maybe_prefix = false;
			rome_prev = 500;
			break;
		case 'M':
			// (no limit for amount of Ms occurring in a row..)
			if (rome_prev) {
				if (rome_prev < 1000 && !maybe_prefix) return(NULL); //smaller digits before us are only allowed if they can be a subtractive prefix to us
				if (rome_prev < 100) return(NULL); //catch previous digits that can be prefix but are too small to work as prefix for the current digit
			}

			if (maybe_prefix) { //was prefix a prefix or a normal digit?
				if (rome_prev == 100) arabic -= 100;
				//else arabic += rome_prev; //not needed because of 'irregular' below: maybe_prefix can never be set to true from an 'M', so we don't need to catch that case <-here.
			}
			arabic += 1000;
			maybe_prefix = false; //irregular ;) simply as it's the highest roman number..
			rome_prev = 1000;
			break;
		case '.':
			// allow one optional final trailing dot
			if (!*(p + 1)) continue;
		default:
			/* Other letters do not belong into roman numbers */
			return(NULL);
		}
	}

	/* Finish up the arabic number and return it too */
	if (arabic_ptr) {
		if (maybe_prefix) arabic += maybe_prefix_val;
		*arabic_ptr = arabic;
	}

	/* Success, return starting position of the roman number */
	return(p0);
}

#endif
