/*
 * cstars - cstars.md / cstars.sql rendering and import.
 * Shared by HTTP export routes and the `--export` / `--import-sql` CLI.
 */

#ifndef CSTARS_README_H
#define CSTARS_README_H

/** Caller frees the result. */
char	*readme_render(void);
/** readme_render_sql. */
char	*readme_render_sql(void);

/** Write cstars.md + cstars.sql under export_dir. Returns 0 on success. */
int	readme_write_exports(const char *export_dir);

/** Restore curated content from a stars-compatible SQL dump (no users). */
int	readme_import_sql(const char *path);

#endif /* !CSTARS_README_H */
