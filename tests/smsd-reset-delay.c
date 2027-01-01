/* Check ResetDelay using the SMSD configuration reader without a modem. */
#include <stdio.h>
#include "../smsd/core.h"

int main(int argc, char **argv)
{
	static const struct {
		const char *option;
		int expected;
	} cases[] = {
		{"", 5},
		{"ResetDelay = 0", 0},
		{"ResetDelay = 30", 30},
		{"ResetDelay = 3600", 3600},
		{"ResetDelay = -1", 5},
		{"ResetDelay = 3601", 5},
		{"ResetDelay = invalid", 5},
		{"ResetDelay = 30s", 5},
		{"ResetDelay = 9999999999999999999999999", 5},
	};
	size_t i;

	if (argc != 2) {
		return 1;
	}
	for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		GSM_SMSDConfig *config;
		GSM_Error error;
		FILE *file = fopen(argv[1], "w");

		if (file == NULL) {
			perror(argv[1]);
			return 1;
		}
		fprintf(file, "[gammu]\nmodel = dummy\nconnection = none\n"
			"[smsd]\nservice = NULL\n%s\n", cases[i].option);
		if (fclose(file) != 0) {
			return 1;
		}
		config = SMSD_NewConfig("test");
		if (config == NULL) {
			return 1;
		}
		error = SMSD_ReadConfig(argv[1], config, FALSE);
		remove(argv[1]);
		if (error != ERR_NONE) {
			fprintf(stderr, "Cannot read SMSD config: %s\n", GSM_ErrorString(error));
			SMSD_FreeConfig(config);
			return 1;
		}
		if (config->resetdelay != cases[i].expected) {
			fprintf(stderr, "%s: expected %d, got %d\n",
				cases[i].option, cases[i].expected, config->resetdelay);
			SMSD_FreeConfig(config);
			return 1;
		}
		SMSD_FreeConfig(config);
	}
	return 0;
}
