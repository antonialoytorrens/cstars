FROM debian:trixie-slim AS ci

ENV DEBIAN_FRONTEND=noninteractive

# Repositori custom propi
ADD http://master.debci.antonialoytorrens.com/key.gpg \
	/etc/apt/keyrings/master.debci.antonialoytorrens.com.gpg
RUN chmod 644 /etc/apt/keyrings/master.debci.antonialoytorrens.com.gpg \
	&& printf 'deb [signed-by=/etc/apt/keyrings/master.debci.antonialoytorrens.com.gpg] http://master.debci.antonialoytorrens.com/debian trixie main\n' \
		> /etc/apt/sources.list.d/master.debci.antonialoytorrens.com.list \
	&& apt-get update \
	&& apt-get -yq full-upgrade \
	&& apt-get -yq install --no-install-recommends \
		ca-certificates curl git make jq pkgconf shellcheck \
		gcc g++ clang clang-tidy clang-tools cppcheck gcovr valgrind bear flawfinder \
		libsqlite3-dev libcurl4-openssl-dev libargon2-dev \
		sonar-scanner \
	&& rm -rf /var/lib/apt/lists/* \
	&& useradd --create-home --shell /bin/bash builder \
	&& mkdir -p /workspace \
	&& chown builder:builder /workspace

USER builder
WORKDIR /workspace
CMD ["bash"]
