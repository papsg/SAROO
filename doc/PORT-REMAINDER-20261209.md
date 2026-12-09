# Remaining selected port follow-ups

These changes compare selected private patches with the public source in its
normal build. Source tests reproduce the missing behavior before each port and
check a valid control after it. They do not establish Saturn hardware timing.

| Audit lead | Original private work by paps-g | Public change | Validation and limit |
| --- | --- | --- | --- |
| 25 | `63e0e2b4`, `saroo-menu-cd-progress.patch` | Report `CD sector TIMEOUT` when the existing no-progress deadline expires. | Exact-source 25-case CD transfer host suite and isolated SuperH menu build pass. This changes only the diagnostic text. |

The [Sega CD Block User's Manual ST-162-062094, sections 4.1–4.3](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=21)
describes drive status and command behavior. The ten-second no-progress budget
is a local firmware policy, not a maximum required by the manual.
