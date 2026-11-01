# Publication manifest policy

This update is source-only. Files were selected from explicit source, test and
license directories into an isolated staging directory. The private workspace
and its migration originals were not turned into a public Git repository.

The publication manifest records SHA-256 hashes of the reviewed snapshot.
Excluded material includes firmware, extracted QNX binaries/libraries, the SDK
and its random executable, VM images, executable release packages, raw logs,
SD contents, user/device identifiers, pairing records, certificates and private
keys. Runtime secrets are provisioned separately and are never public fixtures.

Portable unit results from this staged snapshot are distinct from historical
vehicle and desktop integration results. There is no complete CarPlay installer.
