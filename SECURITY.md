# Security

## Reporting a problem

[Report it privately on GitHub](https://github.com/mattmartinez/Murmur/security/advisories/new). Only you and the maintainer can see the report. Please do not open a public issue for a security problem.

Leave recordings, transcripts, and personal settings out of the report unless they are needed to show the problem.

## What the checks cover

[Blood Security](https://github.com/mattmartinez/Murmur/actions/workflows/blood-security.yml) runs [blood-scanner](https://github.com/hashgraph-online/blood-scanner) on the checkout. It looks for committed secrets, hidden text, and unpinned dependencies, and it lists new permissions in the workflow summary.

The check fails on every high or critical finding except `FFI_SELF` and `UNSAFE_CODE`. Murmur needs native calls and unsafe code for Wayland, PipeWire, and the GPU driver. Review changes to them even when the badge is green.

Blood is pre-alpha. Its [security policy](https://github.com/anomalyco/blood/blob/dev/.github/SECURITY.md) describes the limits of its ownership checks and cryptography. Murmur checks each model download against a pinned SHA-256 digest.
