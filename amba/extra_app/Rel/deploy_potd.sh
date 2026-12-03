#!/bin/sh
#!/bin/sh
set -e

cp potd /usr/local/bin/potd

for lnk in potctl potval setmac setNtpSrv; do
    ln -sf /usr/local/bin/potd "/usr/local/bin/${lnk}"
done