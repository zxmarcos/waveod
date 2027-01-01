# Author: Matt Lalumiere
"""The service's key and self-signed certificate, made once. Phones pin the certificate's SHA-256, so deleting the
files unpairs them. Only making them needs the `cryptography` package."""
import datetime
import hashlib
import os
import ssl

from waveod_studio import paths
from waveod_studio.i18n import tr

KEY, CERT = 'remote-key.pem', 'remote-cert.pem'


def _write_private(path, data):
    tmp = path + '.new'
    fd = os.open(tmp, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(fd, 'wb') as f:
        f.write(data)
    os.replace(tmp, path)


def fingerprint(cert_path):
    """the SHA-256 (32 bytes) of the certificate's DER form"""
    with open(cert_path, encoding='ascii') as f:
        return hashlib.sha256(ssl.PEM_cert_to_DER_cert(f.read())).digest()


def ensure(folder=None):
    """(certificate path, key path), making both when either is missing"""
    folder = folder or paths.data_dir()
    cert, key = os.path.join(folder, CERT), os.path.join(folder, KEY)
    if os.path.isfile(cert) and os.path.isfile(key):
        return cert, key
    try:
        from cryptography import x509
        from cryptography.hazmat.primitives import hashes, serialization
        from cryptography.hazmat.primitives.asymmetric import ec
        from cryptography.x509.oid import ExtendedKeyUsageOID, NameOID
    except ImportError:
        raise RuntimeError(tr('py.remote_need_cryptography')) from None
    private = ec.generate_private_key(ec.SECP256R1())
    name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, 'waveod service')])
    now = datetime.datetime.now(datetime.timezone.utc)
    signed = (x509.CertificateBuilder()
              .subject_name(name).issuer_name(name).public_key(private.public_key())
              .serial_number(x509.random_serial_number())
              .not_valid_before(now - datetime.timedelta(days=1))
              .not_valid_after(now + datetime.timedelta(days=365 * 30))
              .add_extension(x509.SubjectAlternativeName([x509.DNSName('waveod.local')]), critical=False)
              .add_extension(x509.ExtendedKeyUsage([ExtendedKeyUsageOID.SERVER_AUTH]), critical=False)
              .sign(private, hashes.SHA256()))
    os.makedirs(folder, exist_ok=True)
    _write_private(key, private.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                                              serialization.NoEncryption()))
    _write_private(cert, signed.public_bytes(serialization.Encoding.PEM))
    return cert, key
