# Third-party notices

Original MioHere software is MIT. Dependencies and copied third-party components
retain their own terms; the root license does not replace them.

| Component | License / provenance |
| --- | --- |
| MeshCore | MIT, Scott Powell / rippleradios.com; pinned in `scripts/build_firmware.py`; full text in `licenses/MeshCore-MIT.txt` |
| Adafruit nRF52 Arduino framework | LGPL-2.1-or-later at framework level, with component-specific notices; pinned source fetched by the build script; see `licenses/LGPL-2.1.txt` |
| Nordic SoftDevice / SDK binaries | Nordic component-specific licenses; retained in downloaded framework, with relevant text in `licenses/Nordic-SoftDevice.txt` |
| RadioLib | MIT; pinned source/dependency declaration retains upstream notices |
| Arduino Crypto library | MIT-style permission headers, Southern Storm Software; original headers retained in resolved dependency |
| CustomLFS / LittleFS and other framework components | Their upstream component licenses in the pinned source tree |
| TweetNaCl verifier | Public-domain implementation; source import checkpoint in `firmware/issuance/PROVENANCE.json`; [upstream](https://tweetnacl.cr.yp.to/) |
| Owner-provided issuance core | Original source-relative paths and import hashes in PROVENANCE.json; local security hardening documented in its README |

When distributing a linked firmware binary, provide the applicable library source,
modifications and rebuilding/relinking materials required by its license. A root
MIT notice alone is not an LGPL compliance package. Preserve Nordic binary terms;
do not relabel framework/SDK blobs as MioHere's MIT code.

The build scripts pin dependency sources. Hardware designs, operational issuer
material and internal validation captures are not dependencies and are not distributed.
