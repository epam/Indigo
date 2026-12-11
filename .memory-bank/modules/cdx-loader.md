> **Read when:** you change how the binary CDX reader traverses properties or decodes styled text.
> **Skip when:** you only need bracketed groups; see [cdxml-sgroups.md](./cdxml-sgroups.md).

<!-- STUB: covers binary input and styled-text bounds, not the full CDX property or CDXML import model. -->

# Binary CDX loader

## Constraints & traps

- **The file boundary and the property boundary are different.**
  `core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#CDXElement::readPropertySize` checks
  that the length field and the declared payload fit in the actual input before the reader reads
  or skips the property.
- **A valid property span does not make its text offsets valid.** The style table must fit within
  the payload. `core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#CDXTextElement::getText`
  checks that each run's start and end are ordered and within the text *after* that table. Checking
  offsets against the entire file could let a malformed atom label consume bytes from another record.
