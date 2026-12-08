/*
 * GSM_LinkSMS() must not loop forever on a concatenated part whose
 * sequence is impossible (part 0, or past the declared total). Such a part
 * cannot be linked, so it is returned as a message of its own.
 */
#include <gammu.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"

#define MAX_INPUT 8

static GSM_MultiSMSMessage messages[MAX_INPUT];
static GSM_MultiSMSMessage *inputs[MAX_INPUT + 1];
static GSM_MultiSMSMessage *outputs[MAX_INPUT + 1];
static int input_count;

static void reset(void)
{
	memset(messages, 0, sizeof(messages));
	memset(inputs, 0, sizeof(inputs));
	memset(outputs, 0, sizeof(outputs));
	input_count = 0;
}

/* Add a received one-part message with the given UDH (first byte = UDH length) */
static void add_part(const unsigned char *udh, int udh_length)
{
	GSM_SMSMessage *sms = &messages[input_count].SMS[0];

	GSM_SetDefaultSMSData(sms);
	sms->PDU = SMS_Deliver;
	sms->Coding = SMS_Coding_Default_No_Compression;
	EncodeUnicode(sms->Number, "+1234567890", 11);
	EncodeUnicode(sms->SMSC.Number, "+1987654321", 11);
	EncodeUnicode(sms->Text, "Hi", 2);
	sms->Length = 2;
	sms->UDH.Type = UDH_UserUDH;
	sms->UDH.Length = udh_length;
	memcpy(sms->UDH.Text, udh, udh_length);
	GSM_DecodeUDHHeader(NULL, &sms->UDH);

	messages[input_count].Number = 1;
	inputs[input_count] = &messages[input_count];
	input_count++;
}

#define ADD_PART(udh) add_part(udh, sizeof(udh))

/* Link the inputs and return how many messages came out; the part counts
 * of the output messages are written to numbers[] */
static int link_messages(gboolean ems, int *numbers)
{
	int count;

	test_result(GSM_LinkSMS(NULL, inputs, outputs, ems) == ERR_NONE);
	for (count = 0; outputs[count] != NULL; count++) {
		numbers[count] = outputs[count]->Number;
		free(outputs[count]);
		outputs[count] = NULL;
	}
	return count;
}

/* Sum of parts in all output messages, and the largest message */
static void check_output(int count, const int *numbers, int expected_count,
		int expected_parts, int expected_largest)
{
	int i, parts = 0, largest = 0;

	test_result(count == expected_count);
	for (i = 0; i < count; i++) {
		parts += numbers[i];
		if (numbers[i] > largest) largest = numbers[i];
	}
	test_result(parts == expected_parts);
	test_result(largest == expected_largest);
}

int main(void)
{
	int numbers[MAX_INPUT + 1];
	int count;
	gboolean ems;

	/* 8-bit reference 0xCC */
	const unsigned char part0of2[] = {0x05, 0x00, 0x03, 0xCC, 0x02, 0x00};
	const unsigned char part1of2[] = {0x05, 0x00, 0x03, 0xCC, 0x02, 0x01};
	const unsigned char part2of2[] = {0x05, 0x00, 0x03, 0xCC, 0x02, 0x02};
	const unsigned char part3of2[] = {0x05, 0x00, 0x03, 0xCC, 0x02, 0x03};
	const unsigned char part1of0[] = {0x05, 0x00, 0x03, 0xCD, 0x00, 0x01};
	const unsigned char part2of0[] = {0x05, 0x00, 0x03, 0xCD, 0x00, 0x02};
	/* 16-bit reference 0x1234 */
	const unsigned char part0of3_16[] = {0x06, 0x08, 0x04, 0x12, 0x34, 0x03, 0x00};
	/* Concatenation plus another element, decoded as a user UDH */
	const unsigned char composite0of2[] = {0x08, 0x00, 0x03, 0xCE, 0x02, 0x00, 0x70, 0x01, 0x00};

	for (ems = FALSE; ems <= TRUE; ems++) {
		printf("part-0-alone ems=%d\n", ems);
		reset();
		ADD_PART(part0of2);
		count = link_messages(ems, numbers);
		check_output(count, numbers, 1, 1, 1);

		printf("part-0-with-complete-message ems=%d\n", ems);
		reset();
		ADD_PART(part0of2);
		ADD_PART(part1of2);
		ADD_PART(part2of2);
		count = link_messages(ems, numbers);
		check_output(count, numbers, 2, 3, 2);

		printf("part-past-total ems=%d\n", ems);
		reset();
		ADD_PART(part1of2);
		ADD_PART(part3of2);
		ADD_PART(part2of2);
		count = link_messages(ems, numbers);
		check_output(count, numbers, 2, 3, 2);

		/* A total of 0 is invalid too: the parts are not linked
		 * (before, the first-part search joined them) */
		printf("zero-parts ems=%d\n", ems);
		reset();
		ADD_PART(part1of0);
		ADD_PART(part2of0);
		count = link_messages(ems, numbers);
		check_output(count, numbers, 2, 2, 1);

		printf("part-0-16bit ems=%d\n", ems);
		reset();
		ADD_PART(part0of3_16);
		count = link_messages(ems, numbers);
		check_output(count, numbers, 1, 1, 1);
	}

	/* Only the EMS pass decodes the concatenation inside a user UDH */
	printf("composite-part-0\n");
	reset();
	ADD_PART(composite0of2);
	count = link_messages(TRUE, numbers);
	check_output(count, numbers, 1, 1, 1);

	return 0;
}

/* Editor configuration
 * vim: noexpandtab sw=8 ts=8 sts=8 tw=72:
 */
