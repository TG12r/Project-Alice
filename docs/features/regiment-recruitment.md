# US1. Regiment recruitment

> [!NOTE]
> **Cambios en este fork (`TG12r/Project-Alice`):** el reclutamiento terrestre ahora consume un pool nacional de **Manpower** (en lugar de depender únicamente de una POP de soldados individual por provincia), escala los costes en dinero y manpower según especialización, tecnología y sobre-extensión, aplica drenaje demográfico del 40%, penalizaciones por fatiga de guerra / sobre-límite de fuerza y bloqueo por falta de proveedor accesible para bienes militares estratégicos. Ver [Mecánicas del fork](../es-es/mecanicas_fork.md#1-sistema-de-manpower-y-reclutamiento).

**As a Nation,**
**I want to recruit a regiment,**
**So that it appears in my army.**

**Acceptance Criteria:**
| AC1 | Regiment of a particular type is recruited in a province by a nation |
| AC2 | Regiment can be recruited only if one of the province pops allow new recruitment |
| AC3 | Regiment of a type can be recruited only if that type is available to the nation |
| AC4 | Regiment recruitment finishes when all goods for the recruitment have been purchased and consumed by the construction |
| AC5 | Regiment recruitment cannot be finished faster than unit construction time |
| AC7 | When several regiment constructions happen in a province simultaneously, they all progress simultaneously |

**Definition of Done:**
- [X] All acceptance criteria are met.
- [X] Code is reviewed and approved.
- [ ] Necessary tests are written and pass.
- [X] Documentation is updated, if applicable.
- [x] Feature is available in release versions of PA.
