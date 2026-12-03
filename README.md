# cstars

A personal tool for curating an "awesome list" of upstream projects, checked
against [Software Heritage](https://www.softwareheritage.org/).

## Quick start

```sh
cp .env.example .env   # bind/port/SWH token - no admin credentials
make build
make create-admin      # interactive: username + password
make run               # ./cstars --serve → http://127.0.0.1:48889/login
```

## Usage

```sh
make build                 # ./cstars
make DEBUG=1 build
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
├── models/
├── lib/
├── middleware/
├── controllers/
├── views/
├── schema.sql
└── templates/
po/
locale/
```

## Data

- `data/cstars.db`: SQLite primary store (users, categories, sources, swh_cache).
- `public/cstars.md`, `public/cstars.sql`: export/backup (SQL has no sensitive data).

## Cron

See `cronjobs` and `debian/cstars.cron.d`: hourly `./cstars --swh-check`.

## i18n

GNU gettext. UI strings in `po/*.po`; compile with `make locales`.
English is the default; other locales load from `locale/*/LC_MESSAGES/`.

### Built With

*   [ecewo](https://github.com/ecewo/ecewo) - asynchronous C web framework
*   [SQLite](https://www.sqlite.org/) - primary storage
*   [libcurl](https://curl.se/libcurl/) - Software Heritage API HTTP requests
*   [argon2](https://github.com/P-H-C/phc-winner-argon2) - password hashing
*   [gettext](https://www.gnu.org/software/gettext/) - translations
*   [Unity](https://github.com/ThrowTheSwitch/Unity) - unit tests

## License

GPL-3.0-or-later
