# Project confidentiality rules

User requirement (2026-12-04): do not expose the project, code, messages, purpose, data or results to other repositories or third parties. Work only within the user's approved private repository.

- Public upstream source is read-only. No commit, push, fork, issue, PR, discussion, comment, report or project-identifying query to an upstream repository or author.
- Do not publish or change repository visibility. Do not upload proprietary source, test data, reports, benchmarks, artifacts or review packages to external services. External independent review requires separate explicit user authorization; the existing review gate is not authorization to transmit.
- Normal builds remain independent of vendor libraries. Vendor tests use synthetic inputs and pinned public source only; no real product/operational datasets.
- GitHub-hosted CI is the existing approved private-repository workflow, not a closed network. Limit workflow tokens to contents: read, do not persist checkout credentials, do not add secrets or external upload steps. Vendor fetch/build runs before private checkout and is manually triggered; no credentials supplied to upstream Git fetch. This is defense in depth, not isolation of executable upstream code.
- Before any actual confidential product code or operational data is introduced into CI, require user-approved isolated/offline infrastructure and access controls. A private repository and read-only token cannot guarantee that nobody else can access data. Repo collaborators, service provider access, runner network and retention settings require owner review.
- No external reviewer upload or external notification automation without explicit authorization. Keep review findings and status records within the approved private repository.

2026-12-05 owner-approved module relocation: the user's separate private ryudegel/dds-xtypes and ryudegel/DynamicType repositories may contain their own CDR adapters and their project-specific integration records. Verified private before move. Generic core remains in dds-cdr. This narrow authorized relocation is not permission for any unrelated cross-repository sharing, public publication, external review upload, secrets, or operational data transmission. All other restrictions remain.
