FROM ubuntu@sha256:224a1869083a311ef3f13648a154ba79832fbef6364d31493642ca03082da254

# Bootstrap HTTPS with Ubuntu's public CA package, verified against the Noble
# package index. The build host fetches this before the minimal image has CAs.
ADD --checksum=sha256:641de77d8f142cfd62a1a6f964ba67b20754d3337c480efb529d086075a06c9a \
    https://archive.ubuntu.com/ubuntu/pool/main/c/ca-certificates/ca-certificates_20240203_all.deb /tmp/bootstrap-ca.deb

# Quartus supplies its own compiler libraries; its CLI still links GLib.
# The vendor launcher selects en_US.UTF-8 even for command-line builds.
RUN dpkg-deb -x /tmp/bootstrap-ca.deb /tmp/bootstrap-ca \
    && cat /tmp/bootstrap-ca/usr/share/ca-certificates/mozilla/*.crt > /tmp/bootstrap-ca.crt \
    && sed -i 's|http://|https://|g' /etc/apt/sources.list.d/ubuntu.sources \
    && apt-get -o Acquire::https::CaInfo=/tmp/bootstrap-ca.crt -o Acquire::https::Timeout=20 -o Acquire::Retries=1 -o Acquire::ForceIPv4=true update \
    && apt-get -o Acquire::https::CaInfo=/tmp/bootstrap-ca.crt -o Acquire::https::Timeout=20 -o Acquire::Retries=1 -o Acquire::ForceIPv4=true install -y --no-install-recommends ca-certificates libglib2.0-0t64 locales \
    && localedef -i en_US -f UTF-8 en_US.UTF-8 \
    && dpkg-query -W > /saroo-runtime-packages.txt \
    && rm -rf /var/lib/apt/lists/* /tmp/bootstrap-ca*
ENV LANG=en_US.UTF-8

# Native ARM interpreter for x86 tools with instructions absent from Rosetta.
# Keep only the required interpreter and its original license notices.
ADD --checksum=sha256:bb194fdc8c20a11b30e69cae469152942fb7921a0634dac5bea8e82cf6c807ae \
    https://deb.debian.org/debian/pool/main/q/qemu/qemu-user_10.0.11+ds-0+deb13u1_arm64.deb /tmp/qemu.deb
RUN dpkg-deb -x /tmp/qemu.deb /tmp/qemu \
    && mkdir /saroo \
    && cp /tmp/qemu/usr/bin/qemu-x86_64 /saroo/qemu-x86_64-static \
    && cp -a /tmp/qemu/usr/share/doc/qemu-user /saroo/qemu-notices \
    && rm -rf /tmp/qemu /tmp/qemu.deb
COPY run-quartus.sh /saroo/run-quartus.sh
