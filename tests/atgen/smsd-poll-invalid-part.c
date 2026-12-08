/*
 * A stored part of a concatenated SMS with an impossible sequence (part 0,
 * or past the declared total) must not hang the receive poll in GSM_LinkSMS(), and must
 * not be held as an incomplete message until MultipartTimeout, since no
 * other part can complete it. It is processed as a message of its own.
 */
#include <gammu-message.h>
#include "test_helper.h"
#include "../../include/gammu-smsd.h"
#include "../../smsd/core.h"
#include "../../libgammu/gsmstate.h"
#include "../../smsd/services/null.h"

GSM_Error SMSD_ConfigureLogging(GSM_SMSDConfig *Config, gboolean uselog);
gboolean SMSD_CheckSMSStatus(GSM_SMSDConfig *Config);

/* Part "0" of 2 (8-bit reference 0xCD): "Hi" */
#define PART0 "07918497483252F0440B918496445078F70008712132014474400A050003CD020000480069"
/* Part 3 of 2 (8-bit reference 0xCE): "Hi" */
#define PART3 "07918497483252F0440B918496445078F70008712132014474400A050003CE020300480069"
/* A complete two-part message (8-bit reference 0xCC): "Hi" + "!!" */
#define PART1 "07918497483252F0440B918496445078F70008712132014474400A050003CC020100480069"
#define PART2 "07918497483252F0440B918496445078F70008712132014474400A050003CC020200210021"

/* What the storage backend got */
static int saved_messages;
static int saved_parts;
static int largest_message;

static GSM_Error save_inbox(GSM_MultiSMSMessage *sms, GSM_SMSDConfig *Config,
		GSM_StringArray *Locations, GSM_StringArray *SentIDs)
{
	UNNEEDED(Config);
	UNNEEDED(Locations);
	UNNEEDED(SentIDs);
	saved_messages++;
	saved_parts += sms->Number;
	if (sms->Number > largest_message) {
		largest_message = sms->Number;
	}
	return ERR_NONE;
}

int main(void)
{
	GSM_StateMachine *s = setup_state_machine();
	GSM_Phone_ATGENData *Priv = setup_at_engine(s);
	GSM_SMSDStatus status;
	GSM_SMSDService service;
	GSM_SMSDConfig *config = SMSD_NewConfig("test");

	const char *poll[] = {
		/* AT+CPMS=? */
		"+CPMS: (\"SM\"),(\"SM\"),(\"SM\")\r",
		"OK\r\n",
		/* AT+CPMS="SM","SM","SM" */
		"+CPMS: 4,30,4,30,4,30\r",
		"OK\r\n",
		/* SMS status: AT+CPMS? */
		"+CPMS: \"SM\",4,30,\"SM\",4,30,\"SM\",4,30\r",
		"OK\r\n",
		/* Reading starts with AT+CPMS? */
		"+CPMS: \"SM\",4,30,\"SM\",4,30,\"SM\",4,30\r",
		"OK\r\n",
		/* AT+CMGL=4 */
		"+CMGL: 1,1,,29\r",
		PART0 "\r",
		"+CMGL: 2,1,,29\r",
		PART1 "\r",
		"+CMGL: 3,1,,29\r",
		PART2 "\r",
		"+CMGL: 4,1,,29\r",
		PART3 "\r",
		"OK\r\n",
		/* Delete part "0": AT+CPMS="SM", AT+CMGR=1, AT+CPMS="SM","SM","SM", AT+CMGD=1 */
		"+CPMS: 4,30,4,30,4,30\r",
		"OK\r\n",
		"+CMGR: 1,,29\r",
		PART0 "\r",
		"OK\r\n",
		"OK\r\n",
		"OK\r\n",
		/* Delete part 1: the same sequence */
		"+CPMS: 4,30,4,30,4,30\r",
		"OK\r\n",
		"+CMGR: 1,,29\r",
		PART1 "\r",
		"OK\r\n",
		"OK\r\n",
		"OK\r\n",
		/* Delete part 2 */
		"+CPMS: 4,30,4,30,4,30\r",
		"OK\r\n",
		"+CMGR: 1,,29\r",
		PART2 "\r",
		"OK\r\n",
		"OK\r\n",
		"OK\r\n",
		/* Delete part 3 of 2 */
		"+CPMS: 4,30,4,30,4,30\r",
		"OK\r\n",
		"+CMGR: 1,,29\r",
		PART3 "\r",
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
	s->Phone.Data.RequestID = ID_None;
	Priv->SIMSMSMemory = AT_AVAILABLE;

	/* As SMSD_MainLoop sets them up */
	config->IncompleteMessageID = -1;
	config->IncompleteMessageTime = 0;

	SET_RESPONSES(poll);
	test_result(SMSD_CheckSMSStatus(config));
	/* The complete message is linked, the other two are saved on their own */
	test_result(saved_messages == 3);
	test_result(saved_parts == 4);
	test_result(largest_message == 2);
	test_result(status.Received == 4);
	/* Nothing is left waiting for other parts */
	test_result(config->IncompleteMessageID == -1);
	test_result(config->IncompleteMessageTime == 0);
	test_result(strcmp((const char *)last_command(), "AT+CMGD=4\r") == 0);

	SMSD_FreeConfig(config);
	return 0;
}

/* Editor configuration
 * vim: noexpandtab sw=8 ts=8 sts=8 tw=72:
 */
