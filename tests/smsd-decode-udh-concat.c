/* Tests for SMSD_DecodeUserUDHConcat() on well formed and malformed user UDH. */
#include <gammu.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../smsd/core.h"
#include "common.h"

/*
 * Build a user UDH from the given bytes (the first byte is the header
 * length) and preset the part fields, so that a failed decode can be
 * checked to leave them alone.
 */
static void set_udh(GSM_UDHHeader *udh, const unsigned char *bytes, int length)
{
	memset(udh, 0, sizeof(*udh));
	udh->Type = UDH_UserUDH;
	udh->Length = length;
	memcpy(udh->Text, bytes, length);
	udh->ID8bit = 77;
	udh->ID16bit = 77;
	udh->PartNumber = 77;
	udh->AllParts = 77;
}

static void check_rejected(const char *name, const unsigned char *bytes, int length)
{
	GSM_UDHHeader udh;

	printf("%s\n", name);
	set_udh(&udh, bytes, length);
	test_result(!SMSD_DecodeUserUDHConcat(&udh));
	test_result(udh.ID8bit == 77);
	test_result(udh.ID16bit == 77);
	test_result(udh.PartNumber == 77);
	test_result(udh.AllParts == 77);
}

#define REJECTED(name, bytes) check_rejected(name, bytes, sizeof(bytes))

int main(void)
{
	GSM_UDHHeader udh;

	/* Concatenation (8-bit reference 0xCD, part 1 of 2) plus element 0x70 */
	const unsigned char composite8[] = {0x08, 0x00, 0x03, 0xCD, 0x02, 0x01, 0x70, 0x01, 0x00};
	/* Concatenation (16-bit reference 0x1234, part 2 of 3) plus element 0x70 */
	const unsigned char composite16[] = {0x09, 0x08, 0x04, 0x12, 0x34, 0x03, 0x02, 0x70, 0x01, 0x00};

	const unsigned char only_length[] = {0x00};
	const unsigned char wrong_length[] = {0x05, 0x70, 0x01, 0x00};
	const unsigned char truncated_element[] = {0x04, 0x70, 0x01, 0x00, 0x05};
	const unsigned char element_too_long[] = {0x03, 0x00, 0x03, 0xCC};
	const unsigned char short_concat8[] = {0x04, 0x00, 0x02, 0xCC, 0x02};
	const unsigned char short_concat16[] = {0x05, 0x08, 0x03, 0x12, 0x34, 0x02};
	const unsigned char two_concat8[] = {0x0A, 0x00, 0x03, 0xCC, 0x02, 0x01, 0x00, 0x03, 0xCD, 0x02, 0x01};
	const unsigned char concat8_and_16[] = {0x0B, 0x00, 0x03, 0xCC, 0x02, 0x01, 0x08, 0x04, 0x12, 0x34, 0x02, 0x01};
	const unsigned char no_concat[] = {0x03, 0x70, 0x01, 0x00};
	unsigned char too_long[GSM_MAX_UDH_LENGTH + 1];

	printf("composite-8bit\n");
	set_udh(&udh, composite8, sizeof(composite8));
	test_result(SMSD_DecodeUserUDHConcat(&udh));
	test_result(udh.ID8bit == 0xCD);
	test_result(udh.ID16bit == -1);
	test_result(udh.AllParts == 2);
	test_result(udh.PartNumber == 1);

	printf("composite-16bit\n");
	set_udh(&udh, composite16, sizeof(composite16));
	test_result(SMSD_DecodeUserUDHConcat(&udh));
	test_result(udh.ID8bit == -1);
	test_result(udh.ID16bit == 0x1234);
	test_result(udh.AllParts == 3);
	test_result(udh.PartNumber == 2);

	printf("not-user-udh\n");
	set_udh(&udh, composite8, sizeof(composite8));
	udh.Type = UDH_ConcatenatedMessages;
	test_result(!SMSD_DecodeUserUDHConcat(&udh));
	test_result(udh.AllParts == 77);

	REJECTED("only-length", only_length);
	REJECTED("wrong-length", wrong_length);
	REJECTED("truncated-element", truncated_element);
	REJECTED("element-too-long", element_too_long);
	REJECTED("short-concat-8bit", short_concat8);
	REJECTED("short-concat-16bit", short_concat16);
	REJECTED("two-concat-8bit", two_concat8);
	REJECTED("concat-8bit-and-16bit", concat8_and_16);
	REJECTED("no-concat", no_concat);

	/* Longer than the UDH buffer can hold, as a corrupted record would say */
	memset(too_long, 0, sizeof(too_long));
	too_long[0] = GSM_MAX_UDH_LENGTH;
	printf("too-long\n");
	set_udh(&udh, too_long, GSM_MAX_UDH_LENGTH);
	udh.Length = GSM_MAX_UDH_LENGTH + 1;
	test_result(!SMSD_DecodeUserUDHConcat(&udh));
	test_result(udh.AllParts == 77);

	return 0;
}

/* Editor configuration
 * vim: noexpandtab sw=8 ts=8 sts=8 tw=72:
 */
