# Security Policy

## Reporting a Vulnerability

Please report security issues privately rather than opening a public issue.

- Use GitHub's **Report a vulnerability** (private security advisory) on this
  repository once it is public.
- Otherwise, use the contact details at <https://potafree.net/shinphony>.

Please include the commit or version, build flags, platform, impact, and a
minimal Mermaid input that reproduces the problem. We aim to acknowledge reports
within a few days and ship a fix before disclosing details.

## Threat Model

CMermaid parses untrusted Mermaid flowchart source text in-process with no
filesystem, network, or subprocess access. It compiles with `-fno-exceptions`
and `-fno-rtti` and enforces explicit input limits (`1 MiB` source size,
`5,000` nodes, `20,000` edges, `1,000` subgraphs) and finite-value guards on
emitted geometry and host text-measurement callbacks.

Because CMermaid is intended to run on untrusted Markdown input, crashes,
out-of-bounds memory accesses, unbounded allocations, infinite loops, and
non-finite coordinate escapes are treated as security bugs.
