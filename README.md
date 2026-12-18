# Project Alice

Motor abierto de Victoria 2 basado en [schombert/Project-Alice](https://github.com/schombert/Project-Alice). Este repositorio corresponde al fork mantenido en [TG12r/Project-Alice](https://github.com/TG12r/Project-Alice), enfocado en dinamizar el reclutamiento militar por **Manpower nacional**, equilibrar la guerra y las anexiones, e introducir un sistema de **comercio bilateral semi-manual con desesperación fiscal de la IA**.

> [!IMPORTANT]
> **¿Acabas de instalar o actualizar este fork?**
> Debes reemplazar **`Alice.exe`**, **`launch_alice.exe`** y la carpeta **`assets/`** (especialmente `assets/alice.gui`) en tu directorio de Victoria 2 y **regenerar el escenario desde `launch_alice.exe`** antes de jugar en solitario o en multijugador.

---

## Principales cambios de este fork

| Área | Qué cambia | Referencia rápida |
| :--- | :--- | :--- |
| **Ejército y Manpower** | Pool nacional de **Manpower** alimentado por población, gastos de defensa, drenaje demográfico del 40%, penalización por fatiga de guerra y escalado de coste según especialización y tecnología. | [Guía de mecánicas](./docs/es-es/mecanicas_fork.md#1-sistema-de-manpower-y-reclutamiento) |
| **Sobre-límite de fuerza** | Mantener ejércitos por encima del límite reclutable dispara el mantenimiento hasta **3.0x**, reduce refuerzos hasta **0.50x** y añade hasta **+5%** de deserción mensual. | [Guía de mecánicas](./docs/es-es/mecanicas_fork.md#sobre-extensión-y-penalizaciones-por-sobre-límite) |
| **Interfaz de reclutamiento** | Unidades aún bloqueadas visibles en gris para inspeccionar requisitos; `Shift + clic` muestra el desglose detallado del coste (incluyendo sustitución de materiales con dinero). | [Guía de mecánicas](./docs/es-es/mecanicas_fork.md#interfaz-de-reclutamiento) |
| **Anexión total** | Permite justificar y exigir la anexión completa de naciones independientes al lograr ocupación total, con infamia escalada según número de estados en naciones civilizadas (hasta **4.5x**). | [Guía de mecánicas](./docs/es-es/mecanicas_fork.md#2-anexión-total-e-infamia) |
| **Comercio bilateral e IA** | Acuerdos diarios entre países con multiplicador elegible (**0.75x**, **1.00x**, **1.25x**, **1.50x**). La IA evalúa **desesperación fiscal** (tesoro, deuda, guerra, bancarrota) y genera propuestas cada 15 días. | [Guía de mecánicas](./docs/es-es/mecanicas_fork.md#3-comercio-bilateral-y-desesperación-fiscal-de-la-ia) |
| **Suministro militar y fábricas** | Insumos militares estratégicos (`small_arms`, `artillery`, `ammunition`, `barrels`, `tanks`, `aeroplanes`) exigen un proveedor accesible. Las fábricas iniciales cuestan **-50% de `machine_parts`**. | [Guía de mecánicas](./docs/es-es/mecanicas_fork.md#bloqueo-estratégico-militar-y-fábricas-iniciales) |
| **Nueva UI de Comercio** | Ventana con 4 pestañas (**Mi Mercado**, **Mercado Mundial**, **Contratos**, **Ofertas**) y pop-up bilateral de negociación con producción, relación, estado fiscal y tooltip de decisión de IA. | [Guía de mecánicas](./docs/es-es/mecanicas_fork.md#nueva-interfaz-de-comercio) |

---

## Instalación y Multijugador (Windows)

1. Descarga el paquete desde [Releases](https://github.com/TG12r/Project-Alice/releases) (o compílalo siguiendo la [guía de compilación](./docs/es-es/compilacion_y_tests.md)).
2. Extrae `Alice.exe`, `launch_alice.exe` y la carpeta `assets/` dentro de tu carpeta principal de Victoria 2 (**`Alice.exe` y `launch_alice.exe` deben quedar junto a `v2game.exe`**).
3. Si vienes de otra versión, elimina la carpeta `assets/` anterior antes de copiar la nueva.
4. Ejecuta **`launch_alice.exe`**, selecciona el juego base/mod y pulsa **Crear / Regenerar escenario**.
5. En multijugador, **todos los jugadores deben usar exactamente la misma versión del paquete y regenerar el escenario** antes de unirse o alojar partida (puerto UDP/TCP `1984`).

Para instrucciones detalladas de cómo alojar o unirse a una partida, consulta la [Guía de usuario y multijugador](./docs/es-es/guia_usuario.md).

### Usuarios de Linux (upstream)
- [Documentación original de parámetros Linux](./docs/user_guide.md#linux).

---

## Compilación rápida y pruebas

En Windows (MSVC + CMake, compilación rápida incremental en `RelWithDebInfo`, pruebas Catch2 `[misc_tests]` y compilación `Release` de `Alice` y `launch_alice`):

```powershell
cmake --build build --config RelWithDebInfo --target AliceIncremental -- /m
cmake --build build\tests --config RelWithDebInfo --target tests_project -- /m
$env:PATH = "$PWD\libs;$env:PATH"; .\build\tests\RelWithDebInfo\tests_project.exe "[misc_tests]"
```

Guía completa de compilación, regeneración DCON y despliegue en [Compilación y tests](./docs/es-es/compilacion_y_tests.md).

---

## Documentación del proyecto

### Documentación del fork (Español)
- [Mecánicas implementadas en este fork](./docs/es-es/mecanicas_fork.md)
- [Compilación y pruebas](./docs/es-es/compilacion_y_tests.md)
- [Guía de usuario y multijugador](./docs/es-es/guia_usuario.md)
- [Acerca de Project Alice (Español)](./docs/es-es/about.md) | [Cómo contribuir (Español)](./docs/es-es/contributing.md)

### Documentos de diseño y features actualizados
- [Reclutamiento de regimientos (`regiment-recruitment.md`)](./docs/features/regiment-recruitment.md)
- [Comercio (`trade.md`)](./docs/features/trade.md)
- [Guerra y Warscore (`warscore.md`)](./docs/features/warscore.md)

### Proyecto original y créditos
Este proyecto es un fork de **[schombert/Project-Alice](https://github.com/schombert/Project-Alice)**.
- Discord oficial de Project Alice: [Discord](https://discord.gg/QUJExr4mRn)
- Documentación técnica original: [docs/](./docs/documentation.md) | [User guide (EN)](./docs/user_guide.md) | [Contribuciones (EN)](./docs/contributing.md)
- Traducciones del proyecto original: [简中](./docs/zh-cn/about.md) | [Deutsch](./docs/de-de/about.md) | [Português](./docs/pt/about.md)
- Devlogs upstream: [v1.2.2](./docs/Devlogs/v1.2.2/README.md) | [v1.2.1](./docs/Devlogs/v1.2.1/README.md) | [2024-04](./docs/Devlogs/2024-04/log_en.md)
