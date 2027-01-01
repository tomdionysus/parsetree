# Test data

Real files for the plugins to parse, write back and measure against. They are data,
not part of the library.

- **Kept byte for byte.** Nothing here is formatted, given the header block or
  edited. `.gitattributes` turns off line-ending conversion for this directory. A
  round-trip test compares against these bytes.
- **Each file keeps its own licence**, which is not the repository's MIT licence.
  The first table's files come from the maintainer's own projects, copied by the
  maintainer's decision so that the tests need nothing outside the repository. It
  gives the project each came from, its path there, the commit that last changed
  it, and the licence it carries there. The second table's files come from public
  projects, at the tag named, with the licence texts under `licences/`.
- **Searched before copying** for names, addresses, hosts, callsigns and serial
  numbers. A copyright line is the only place a person's name appears. Addresses
  in the OpenAPI file are documentation ranges and examples; the schema's own
  addresses name the account it is published under.
- The C files are as written, not preprocessed: they include kernel and firmware
  headers that are not here. A C test preprocesses first, where those headers are.

| File | From | Commit | Licence | Bytes | Why |
|---|---|---|---|---|---|
| `json/dagda-library_tiny_fanout.json` | `dagda/dagda/test/data/tree-vectors-0.93.4/library_tiny_fanout.json` | 1e6cf184 | GPL-3.0 | 1,536,673 | 2,544 lines, nested, long hex strings |
| `json/miach-sta-paths-i2s.json` | `miach/workshop/cyclone10lp/10cl025/evidence/sta-timing/json2/i2s-miach/paths_8_slow_1200mv_85c_setup.json` | not tracked there | GPL-3.0 | 3,273,257 | One line of 3 MB: arrays of mixed numbers and strings. Throughput |
| `yaml/athenasip-openapi.yaml` | `athenasip/docs/api/openapi.yaml` | eba0b95 | GPL-3.0 | 107,905 | Deep nesting, block scalars, flow sequences, quoted scalars |
| `yaml/dannan-ci.yml` | `dannan/.github/workflows/ci.yml` | f3f1c866 | GPL-3.0 | 7,287 | A workflow file with literal block scalars |
| `c/radioberry.c` | `corvus-radioberry/driver/kernel/radioberry.c` | 264caa5 | GPL-2.0-or-later | 82,688 | A kernel driver: structs, function pointers, macros |
| `c/rbpcm_dma.c` | `corvus-radioberry/gateware/host/kmod/rbpcm_dma.c` | 09aff40 | GPL-2.0-or-later | 12,106 | A kernel module |
| `c/corvus-lora-ui.c` | `corvus-lora/src/ui/ui.c` | e56a7fe | Apache-2.0 | 30,262 | Firmware, macro-heavy |
| `c/corvus-lora-sx1262.c` | `corvus-lora/src/radio/sx1262.c` | 903372c | Apache-2.0 | 16,210 | A device driver |
| `c/anghammarad-test_identity_plugin.c` | `anghammarad/anghammarad/test/plugin/test_identity_plugin.c` | 4f08634 | GPL-3.0 | 8,875 | Hosted C |
| `c/tenkai-a500-main.c` | `tenkai/tools/amiga/native/a500/main.c` | 8fdeab4 | GPL-3.0 | 25,496 | Hosted C |
| `c/tenkai-a500-trackdisk.c` | `tenkai/tools/amiga/native/a500/trackdisk.c` | 8fdeab4 | GPL-3.0 | 15,117 | Hosted C |
| `c/tenkai-a500-custom.c` | `tenkai/tools/amiga/native/a500/custom.c` | 8fdeab4 | GPL-3.0 | 13,248 | Hosted C |
| `js/tenkai-frames-page.js` | `tenkai/tools/frames/page.js` | 7c041de | GPL-3.0 | 13,772 | Hand-written browser script |
| `js/tenkai-frames-runner.js` | `tenkai/tools/frames/runner.js` | 7c041de | GPL-3.0 | 11,134 | Hand-written browser script |
| `js/athenasip-test-athenasip.mjs` | `athenasip/console/scripts/test-athenasip.mjs` | f382fe3 | GPL-3.0 | 4,648 | A Node module script |
| `yaml/llms-yaml-schema-v1.yaml` | `LLMS.yaml/schema/v1.yaml` | 310bed4 | MIT | 40,607 | A JSON Schema written in YAML: block scalars, deep mappings |
| `csv/miach-pll-loop.csv` | `miach/workshop/cyclone10lp/notes/pll-loop.csv` | d03275c | GPL-3.0 | 44,964 | Numeric and text rows, no quoted fields |
| `ini/mimir.service` | `mimir/packaging/mimir.service` | 0c6211b | GPL-3.0 | 1,408 | A systemd unit with a comment block |
| `ini/macha.service` | `macha/systemd/macha.service` | 004be694 | GPL-3.0 | 1,085 | A systemd unit with template placeholders |
| `ini/kvasir.service` | `kvasir/debian/kvasir.service` | b52a266 | GPL-3.0 | 411 | A small systemd unit |
| `ini/rpiledconfig.editorconfig` | `rpiledconfig/.editorconfig` | d7627c3 | Apache-2.0 | 381 | Sections with glob names |
| `ini/corvus-lora-sdkconfig.defaults` | `corvus-lora/sdkconfig.defaults` | 7a27de0 | Apache-2.0 | 2,351 | Keys and values with no section |
| `ini/toms-api.service` | `toms/deploy/toms-api.service` | 84ea390 | None stated there | 877 | A systemd unit with continued lines |

From public projects:

| File | From | Tag | Licence | Bytes | Why |
|---|---|---|---|---|---|
| `ini/php.ini-development` | `php.ini-development` in the php-src repository | `php-8.3.14` | PHP License 3.01, `licences/PHP-LICENSE.txt` | 73,251 | 1,959 lines, sections, `;` comments on most lines, quoted values. A hard round trip |
| `ini/openssl.cnf` | `apps/openssl.cnf` in the openssl repository | `openssl-3.4.0` | Apache-2.0, `licences/OPENSSL-LICENSE.txt` | 12,328 | 390 lines, sections, `#` comments |

Conformance suites and the larger public corpora are not here: they are fetched
into the build tree (the design, section 11).
