/* cstars - optional KEY=VALUE config file, loaded into the environment. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "envfile.h"

#define ENVFILE_LINE_LEN	8192

void
load_env_file(const char *path)
{
	FILE	*fp;
	char	 line[ENVFILE_LINE_LEN];
	char	*eq;

	fp = fopen(path, "r");
	if (fp == NULL)
		return;		/* optional: no file is not an error */

	while (fgets(line, sizeof(line), fp) != NULL) {
		line[strcspn(line, "\r\n")] = '\0';

		if (line[0] == '\0' || line[0] == '#')
			continue;

		eq = strchr(line, '=');
		if (eq == NULL || eq == line)
			continue;

		*eq = '\0';
		setenv(line, eq + 1, 0);	/* 0: don't clobber a real env var */
	}

	fclose(fp);
}
