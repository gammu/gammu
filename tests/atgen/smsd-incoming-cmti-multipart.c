/*
 * Parts of a concatenated SMS announced by +CMTI must not be processed one
 * by one from the notification cache, which would split the message into
 * separate messages. They stay in the phone memory and the regular receive
 * poll links and processes them together.
 */
#include <gammu-message.h>
#include "test_helper.h"
#include "../../include/gammu-smsd.h"
#include "../../smsd/core.h"
#include "../../libgammu/gsmstate.h"
#include "../../smsd/services/null.h"

GSM_Error SMSD_ConfigureLogging(GSM_SMSDConfig *Config, gboolean uselog);
GSM_Error SMSD_ProcessSMSInfoCache(GSM_SMSDConfig *Config);
gboolean SMSD_CheckSMSStatus(GSM_SMSDConfig *Config);
void SMSD_IncomingSMSCallback(GSM_StateMachine *s, GSM_SMSMessage *sms, void *user_data);

/* Two parts of one UCS-2 message, 8-bit reference 0xCC: "Hi" + "!!" */
#define PART1 "07918497483252F0440B918496445078F70008712132014474400A050003CC020100480069"
#define PART2 "07918497483252F0440B918496445078F70008712132014474400A050003CC020200210021"
/* Part 1/2 with a composite header: concatenation (reference 0xCD) plus
 * another element, which is decoded as a user UDH */
#define COMPOSITE "07918497483252F0440B918496445078F70008712132014474400D080003CD020170010000480069"
/* The same composite header, but for a message of only one part */
#define COMPOSITE_SINGLE "07918497483252F0440B918496445078F70008712132014474400D080003CE010170010000480069"
/* A user header without a concatenation element */
#define USER_UDH "07918497483252F0440B918496445078F7000871213201447440080370010000480069"
/* Single-part message from the other SMSD +CMTI test */
#define SINGLE "07918497483252F0040B918496445078F700007121320144744004D4F29C0E"

/* What the storage backend got */
static int saved_messages;
static int saved_parts;

static GSM_Error save_inbox(GSM_MultiSMSMessage *sms, GSM_SMSDConfig *Config,
		GSM_StringArray *Locations, GSM_StringArray *SentIDs)
{
	UNNEEDED(Config);
	UNNEEDED(Locations);
	UNNEEDED(SentIDs);
	saved_messages++;
	saved_parts += sms->Number;
	return ERR_NONE;
}

static void notify(GSM_StateMachine *s, const char *event)
{
	GSM_Protocol_Message msg;

	msg.Type = 0;
	msg.Length = strlen(event);
	msg.Buffer = (char *)event;
	s->Phone.Data.RequestMsg = &msg;
	test_result(ATGEN_DispatchMessage(s) == ERR_NONE);
}

int main(void)
{
	GSM_Error error;
	GSM_StateMachine *s = setup_state_machine();
	GSM_Phone_ATGENData *Priv = setup_at_engine(s);
	GSM_SMSDStatus status;
	GSM_SMSDService service;
	GSM_SMSDConfig *config = SMSD_NewConfig("test");

	const char *notified_part[] = {
		/* AT+CPMS=? */
		"+CPMS: (\"SM\"),(\"SM\"),(\"SM\")\r",
		"OK\r\n",
		/* AT+CPMS="SM" */
		"+CPMS: 1,30,1,30,1,30\r",
		"OK\r\n",
		/* AT+CMGR=1 */
		"+CMGR: 1,,29\r",
		PART1 "\r",
		"OK\r\n",
	};
	const char *notified_second_part[] = {
		/* AT+CMGR=2 */
		"+CMGR: 1,,29\r",
		PART2 "\r",
		"OK\r\n",
	};
	const char *notified_single[] = {
		/* AT+CMGR=3 */
		"+CMGR: 1,,23\r",
		SINGLE "\r",
		"OK\r\n",
		/* Delete: pre-read AT+CMGR=3, AT+CPMS="SM","SM","SM", AT+CMGD=3 */
		"+CMGR: 1,,23\r",
		SINGLE "\r",
		"OK\r\n",
		"OK\r\n",
		"OK\r\n",
	};
	const char *notified_composite[] = {
		/* AT+CPMS="SM" (the poll left the memory set for deleting) */
		"+CPMS: 1,30,1,30,1,30\r",
		"OK\r\n",
		/* AT+CMGR=4 */
		"+CMGR: 1,,32\r",
		COMPOSITE "\r",
		"OK\r\n",
	};
	const char *notified_composite_single[] = {
		/* AT+CMGR=5 */
		"+CMGR: 1,,32\r",
		COMPOSITE_SINGLE "\r",
		"OK\r\n",
		/* Delete: pre-read AT+CMGR=5, AT+CPMS="SM","SM","SM", AT+CMGD=5 */
		"+CMGR: 1,,32\r",
		COMPOSITE_SINGLE "\r",
		"OK\r\n",
		"OK\r\n",
		"OK\r\n",
	};
	const char *notified_user_udh[] = {
		/* AT+CPMS="SM" (the delete left the memory set for writing) */
		"+CPMS: 1,30,1,30,1,30\r",
		"OK\r\n",
		/* AT+CMGR=6 */
		"+CMGR: 1,,27\r",
		USER_UDH "\r",
		"OK\r\n",
		/* Delete: pre-read AT+CMGR=6, AT+CPMS="SM","SM","SM", AT+CMGD=6 */
		"+CMGR: 1,,27\r",
		USER_UDH "\r",
		"OK\r\n",
		"OK\r\n",
		"OK\r\n",
	};
	const char *poll[] = {
		/* SMS status: AT+CPMS? */
		"+CPMS: \"SM\",2,30,\"SM\",2,30,\"SM\",2,30\r",
		"OK\r\n",
		/* Reading starts with AT+CPMS? */
		"+CPMS: \"SM\",2,30,\"SM\",2,30,\"SM\",2,30\r",
		"OK\r\n",
		/* AT+CMGL=4 */
		"+CMGL: 1,1,,29\r",
		PART1 "\r",
		"+CMGL: 2,1,,29\r",
		PART2 "\r",
		"OK\r\n",
		/* Delete part 1: AT+CPMS="SM", AT+CMGR=1, AT+CPMS="SM","SM","SM", AT+CMGD=1 */
		"+CPMS: 2,30,2,30,2,30\r",
		"OK\r\n",
		"+CMGR: 1,,29\r",
		PART1 "\r",
		"OK\r\n",
		"OK\r\n",
		"OK\r\n",
		/* Delete part 2: the same sequence */
		"+CPMS: 2,30,2,30,2,30\r",
		"OK\r\n",
		"+CMGR: 1,,29\r",
		PART2 "\r",
		"OK\r\n",
		"OK\r\n",
		"OK\r\n",
		/* Sentinel */
		"ERROR\r\n",
	};

	config->debug_level = 255;
	config->logfilename = "stderr";
	config->gsm = s;
	config->gsm->opened = TRUE;
	config->connected = FALSE;
	SMSD_ConfigureLogging(config, TRUE);

	service = SMSDNull;
	service.SaveInboxSMS = save_inbox;
	config->Service = &service;
	config->Service->ReadConfiguration(config);
	config->Service->Init(config);

	memset(&status, 0, sizeof(GSM_SMSDStatus));
	config->Status = &status;

	bind_response_handling(s);
	s->Phone.Data.EnableIncomingSMS = TRUE;
	s->Phone.Data.RequestID = ID_None;
	s->User.IncomingSMS = &SMSD_IncomingSMSCallback;
	s->User.IncomingSMSUserData = config;
	Priv->SIMSMSMemory = AT_AVAILABLE;

	/* Part 1 is announced: read, but neither saved nor deleted */
	SET_RESPONSES(notified_part);
	notify(s, "+CMTI: \"SM\",1\r\n");
	test_result(Priv->SMSInfoCache.cache_used == 1);
	error = SMSD_ProcessSMSInfoCache(config);
	test_result(error == ERR_NONE);
	test_result(strcmp((const char *)last_command(), "AT+CMGR=1\r") == 0);
	test_result(saved_messages == 0);
	test_result(status.Received == 0);
	test_result(Priv->SMSInfoCache.cache_used == 0);

	/* The same for part 2 */
	SET_RESPONSES(notified_second_part);
	notify(s, "+CMTI: \"SM\",2\r\n");
	error = SMSD_ProcessSMSInfoCache(config);
	test_result(error == ERR_NONE);
	test_result(strcmp((const char *)last_command(), "AT+CMGR=2\r") == 0);
	test_result(saved_messages == 0);

	/* A single-part message is still processed and deleted right away */
	SET_RESPONSES(notified_single);
	notify(s, "+CMTI: \"SM\",3\r\n");
	error = SMSD_ProcessSMSInfoCache(config);
	test_result(error == ERR_NONE);
	test_result(strcmp((const char *)last_command(), "AT+CMGD=3\r") == 0);
	test_result(saved_messages == 1);
	test_result(saved_parts == 1);

	/* The regular poll links both parts into one message */
	saved_messages = 0;
	saved_parts = 0;
	SET_RESPONSES(poll);
	test_result(SMSD_CheckSMSStatus(config));
	test_result(saved_messages == 1);
	test_result(saved_parts == 2);
	test_result(status.Received == 3);
	test_result(strcmp((const char *)last_command(), "AT+CMGD=2\r") == 0);

	/* A part with a composite header is recognized too */
	SET_RESPONSES(notified_composite);
	notify(s, "+CMTI: \"SM\",4\r\n");
	error = SMSD_ProcessSMSInfoCache(config);
	test_result(error == ERR_NONE);
	test_result(strcmp((const char *)last_command(), "AT+CMGR=4\r") == 0);
	test_result(saved_messages == 1);
	test_result(Priv->SMSInfoCache.cache_used == 0);

	/* A composite header that says "1 part" is processed right away */
	SET_RESPONSES(notified_composite_single);
	notify(s, "+CMTI: \"SM\",5\r\n");
	error = SMSD_ProcessSMSInfoCache(config);
	test_result(error == ERR_NONE);
	test_result(strcmp((const char *)last_command(), "AT+CMGD=5\r") == 0);
	test_result(saved_messages == 2);
	test_result(saved_parts == 3);

	/* So is a user header without a concatenation element */
	SET_RESPONSES(notified_user_udh);
	notify(s, "+CMTI: \"SM\",6\r\n");
	error = SMSD_ProcessSMSInfoCache(config);
	test_result(error == ERR_NONE);
	test_result(strcmp((const char *)last_command(), "AT+CMGD=6\r") == 0);
	test_result(saved_messages == 3);
	test_result(saved_parts == 4);

	SMSD_FreeConfig(config);
	return 0;
}

/* Editor configuration
 * vim: noexpandtab sw=8 ts=8 sts=8 tw=72:
 */
