FROM debian:trixie-slim AS ci

ENV DEBIAN_FRONTEND=noninteractive

# Repositori custom (ecewo, sonar-scanner, lcov2cobertura, …)
ADD https://dports.antonialoytorrens.com/aat-linux-repository/key.gpg \
	/etc/apt/keyrings/aat.gpg
RUN apt-get update \
	&& apt-get -yq install --no-install-recommends ca-certificates \
	&& update-ca-certificates \
	&& chmod 644 /etc/apt/keyrings/aat.gpg \
	&& printf 'deb [signed-by=/etc/apt/keyrings/aat.gpg] https://dports.antonialoytorrens.com/aat-linux-repository/debian trixie main\n' \
		> /etc/apt/sources.list.d/aat.list \
	&& apt-get update \
	&& apt-get -yq full-upgrade \
	&& apt-get -yq install --no-install-recommends \
		curl git make jq pkgconf shellcheck locales \
		clang clang-tidy clang-tools llvm libclang-rt-dev \
		cppcheck bear flawfinder \
		lcov2cobertura \
		libsqlite3-dev libcurl4-openssl-dev libargon2-dev libgit2-dev \
		libecewo-dev libecewo-cookie-dev libecewo-session-dev \
		libecewo-helmet-dev libecewo-static-dev \
		sonar-scanner \
	&& printf '%s\n' 'en_US.UTF-8 UTF-8' 'ca_ES.UTF-8 UTF-8' 'es_ES.UTF-8 UTF-8' \
		> /etc/locale.gen \
	&& locale-gen \
	&& rm -rf /var/lib/apt/lists/* \
	&& useradd --create-home --shell /bin/bash builder \
	&& mkdir -p /workspace \
	&& chown builder:builder /workspace

USER builder
WORKDIR /workspace
CMD ["bash"]
