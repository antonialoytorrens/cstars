# cstars

A personal tool for curating an "awesome list" of upstream projects, checked
against [Software Heritage](https://www.softwareheritage.org/).

## Quick start

```sh
cp .env.example .env   # bind/port/SWH token — no admin credentials
make build
make create-admin      # interactive: username + password
make run               # ./cstars --serve → http://127.0.0.1:48889/login
```

## Usage

```sh
make build                 # ./cstars
make DEBUG=1 build
make ENABLE_GETTEXT=0 build  # no libintl; loads po/*.po directly
make locales               # po/*.po → locale/*/LC_MESSAGES/*.mo
make create-admin          # ./cstars --create-admin
make run                   # ./cstars --serve
make swh-check             # one Software Heritage sweep
make export                # public/cstars.md + cstars.sql
make import-sql            # restore content from public/cstars.sql (no users)
```

CLI (single binary):

```text
./cstars --help|-h
./cstars --serve|-s
./cstars --create-admin|-c [username]
./cstars --swh-check
./cstars --export|-e [dir]
./cstars --import-sql|-i <file>
```

No arguments prints the same usage and exits with status 1.

Environment is read from process env, then local `.env`, then
`/etc/cstars/cstars.conf`.

## Layout

```
src/
├── models/        source, category, admin/users, swh_cache — SQLite
├── lib/           db, store helpers, SWH, README/SQL export, gettext i18n
├── middleware/    session auth (ecewo-session), CSRF
├── controllers/   route handlers
├── views/         $VAR$ template engine
├── schema.sql     SQLite DDL (stars + users.language)
└── templates/     HTML
po/                gettext catalogs (en, ca, es)
locale/            compiled .mo (when ENABLE_GETTEXT=1)
```

## Data

- `data/cstars.db`: SQLite primary store (users, categories, sources, swh_cache).
- `public/cstars.md`, `public/cstars.sql`: export/backup (SQL has no sensitive data).

## Cron

See `cronjobs` and `debian/cstars.cron.d`: hourly `./cstars --swh-check`.

## i18n

GNU gettext is used for translation. UI strings live in `po/*.po`.
On UNIX systems without gettext/libintl, it can be disabled:

```sh
make ENABLE_GETTEXT=0 build
```

That loads `po/*.po` at runtime with a small built-in parser (en/ca/es still work).
TODO: remove the built-in parser.

### Built With

*   [ecewo](https://github.com/ecewo/ecewo) - asynchronous C web framework
*   [SQLite](https://www.sqlite.org/) - primary storage
*   [libcurl](https://curl.se/libcurl/) - Software Heritage API HTTP requests
*   [argon2](https://github.com/P-H-C/phc-winner-argon2) - password hashing
*   [gettext](https://www.gnu.org/software/gettext/) - translations (optional)
*   [Unity](https://github.com/ThrowTheSwitch/Unity) - unit tests

## License

GPL-3.0-or-later
