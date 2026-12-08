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

## Building

Install the required dependencies (e.g. on Debian/Ubuntu):

```sh
sudo apt update
sudo apt install build-essential pkgconf \
  libecewo-dev libecewo-cookie-dev libecewo-session-dev \
  libecewo-helmet-dev libecewo-static-dev \
  libsqlite3-dev libcurl4-openssl-dev libargon2-dev libgit2-dev
```

Compile the project:

```sh
make
```

For production builds, disable local `.env` loading at compile time.
By default, configuration loads in order from process environment
variables, a local `.env` file, and `/etc/cstars/cstars.conf`:

```sh
make NO_DOTENV=1
```

You can also disable your list from the public eye with the following
(and require authentication to view it):

```
CSTARS_PUBLIC_EXPORT=0
```

Set it in `.env` or `/etc/cstars/cstars.conf` (`1` is the default).

## Data

- `data/cstars.db`: SQLite primary store (users, categories, sources, swh_cache).
- `public/cstars.md`, `public/cstars.sql`: export/backup (SQL has no sensitive data).

## systemd

The Debian package ships `cstars.service`. After install:

```sh
systemctl enable --now cstars
```

## Cron

See `cronjobs` for needed periodic runs. Useful for checking Software Heritage
availability and repository origin availability. Checker logs go to
`/var/log/cstars/swh.log` and `/var/log/cstars/origin.log`.

Without the Debian package, create the log directory once:

```sh
install -d -o cstars -g cstars -m 0750 /var/log/cstars
```

## i18n

Translations are supported: UI strings are in `po/*.properties`, with English
as the base source.

### Built With

*   [ecewo](https://github.com/ecewo/ecewo) - asynchronous C web framework
*   [SQLite](https://www.sqlite.org/) - primary storage
*   [libcurl](https://curl.se/libcurl/) - Software Heritage API HTTP requests
*   [argon2](https://github.com/P-H-C/phc-winner-argon2) - password hashing
*   [Unity](https://github.com/ThrowTheSwitch/Unity) - unit tests

## License

GPL-3.0-or-later
