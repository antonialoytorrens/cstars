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

You can view the command line usage when building the program by issuing
the following:

```sh
make help
```

You can view the command line usage when running the program by issuing
the following:

```sh
./cstars
```

Environment is read from process env, then local `.env`, then
`/etc/cstars/cstars.conf`. In production, I encourage disabling relative path
`.env` reading by setting `NO_DOTENV=1` in compilation stage.

`CSTARS_PUBLIC_EXPORT` (default `true`) serves GET `/cstars.md` and
GET `/cstars.sql` without login. Set it to `false` to require a session.

## Data

- `data/cstars.db`: SQLite primary store (users, categories, sources, swh_cache).
- `public/cstars.md`, `public/cstars.sql`: export/backup (SQL has no sensitive data).

## Cron

See `cronjobs` for needed periodic runs. Useful for checking Software Heritage
availability and repository origin availability.

## i18n

UI strings in `po/*.properties`. `make locales` regenerates
`src/includes/locales/*.h`, which are compiled into the binary.
English is the fallback; no system locales or gettext required.

### Built With

*   [ecewo](https://github.com/ecewo/ecewo) - asynchronous C web framework
*   [SQLite](https://www.sqlite.org/) - primary storage
*   [libcurl](https://curl.se/libcurl/) - Software Heritage API HTTP requests
*   [argon2](https://github.com/P-H-C/phc-winner-argon2) - password hashing
*   [Unity](https://github.com/ThrowTheSwitch/Unity) - unit tests

## License

GPL-3.0-or-later
