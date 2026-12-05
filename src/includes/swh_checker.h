/*
 * cstars - one Software Heritage sweep (cron / CLI).
 */

#ifndef CSTARS_SWH_CHECKER_H
#define CSTARS_SWH_CHECKER_H

/** Assumes load_config / store_verify_dirs already done as needed.
 * Initializes and cleans up the SWH HTTP client itself. Returns 0 on success. */
/** swh_checker_run. */
int	swh_checker_run(void);

#endif /* !CSTARS_SWH_CHECKER_H */
