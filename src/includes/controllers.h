/* cstars - route handlers. */

#ifndef CSTARS_CONTROLLERS_H
#define CSTARS_CONTROLLERS_H

#include "ecewo.h"

/** auth */
void	route_login_get(ecewo_request_t *, ecewo_response_t *);
/** route_login_post. */
void	route_login_post(ecewo_request_t *, ecewo_response_t *);
/** route_logout. */
void	route_logout(ecewo_request_t *, ecewo_response_t *);

/** profile + language */
void	route_profile_get(ecewo_request_t *, ecewo_response_t *);
/** route_profile_post. */
void	route_profile_post(ecewo_request_t *, ecewo_response_t *);
/** route_lang_set. */
void	route_lang_set(ecewo_request_t *, ecewo_response_t *);

/** sources */
void	route_home(ecewo_request_t *, ecewo_response_t *);
/** route_sources_list. */
void	route_sources_list(ecewo_request_t *, ecewo_response_t *);
/** route_source_get. */
void	route_source_get(ecewo_request_t *, ecewo_response_t *);
/** route_source_post. */
void	route_source_post(ecewo_request_t *, ecewo_response_t *);
/** route_source_new_get. */
void	route_source_new_get(ecewo_request_t *, ecewo_response_t *);
/** route_source_new_post. */
void	route_source_new_post(ecewo_request_t *, ecewo_response_t *);

/** categories */
void	route_categories_list(ecewo_request_t *, ecewo_response_t *);
/** route_category_create. */
void	route_category_create(ecewo_request_t *, ecewo_response_t *);
/** route_category_get. */
void	route_category_get(ecewo_request_t *, ecewo_response_t *);
/** route_category_post. */
void	route_category_post(ecewo_request_t *, ecewo_response_t *);
/** route_categories_css. */
void	route_categories_css(ecewo_request_t *, ecewo_response_t *);

/** sources bulk actions */
void	route_sources_bulk(ecewo_request_t *, ecewo_response_t *);

/** README / export */
void	route_readme(ecewo_request_t *, ecewo_response_t *);
/** route_readme_sql. */
void	route_readme_sql(ecewo_request_t *, ecewo_response_t *);

#endif /* !CSTARS_CONTROLLERS_H */
