/* cstars - GET /cstars.md and GET /cstars.sql */

#include <stdlib.h>
#include <string.h>

#include "ecewo.h"

#include "app.h"
#include "controllers.h"
#include "middleware.h"
#include "readme.h"

void
route_readme(ecewo_request_t *req, ecewo_response_t *res)
{
	char	*md;

	if (!app_cfg.public_export && !require_auth(req, res))
		return;

	md = readme_render();
	ecewo_header_set(res, "Content-Type", "text/markdown; charset=utf-8");
	ecewo_send(res, ECEWO_OK, md, strlen(md));
	free(md);
}

void
route_readme_sql(ecewo_request_t *req, ecewo_response_t *res)
{
	char	*sql;

	if (!app_cfg.public_export && !require_auth(req, res))
		return;

	sql = readme_render_sql();
	ecewo_header_set(res, "Content-Type", "application/sql; charset=utf-8");
	ecewo_send(res, ECEWO_OK, sql, strlen(sql));
	free(sql);
}
