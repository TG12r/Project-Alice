# Compilación, regeneración DCON y pruebas (Windows)

Guía práctica para compilar el proyecto localmente en Windows con MSVC y CMake, regenerar los contenedores DCON y ejecutar la suite de pruebas Catch2.

---

## Prerrequisitos

- **Visual Studio 2022** (o Build Tools con MSVC v143 / C++20 y Windows SDK).
- **CMake** (incluido con Visual Studio o instalado en `PATH`).
- Copiar los archivos modificados a tu carpeta de Victoria 2 al probar en el juego real.

---

## 1. Regenerar DCON (si modificas `dcon_generated.txt`)

Siempre que cambies esquemas como `trade_contract` en [dcon_generated.txt](../../src/gamestate/dcon_generated.txt), regenera los encabezados antes de compilar:

```powershell
cmake --build build --config RelWithDebInfo --target GENERATE_CONTAINER
```

---

## 2. Compilación incremental rápida (`RelWithDebInfo`)

Para iterar rápido sin recompilar el *unity build* completo ni optimizaciones largas de `Release`:

```powershell
cmake --build build --config RelWithDebInfo --target AliceIncremental -- /m
```

Esto genera `build\RelWithDebInfo\AliceIncremental.exe`.

---

## 3. Compilar y ejecutar las pruebas unitarias (`tests_project`)

El proyecto de pruebas vive bajo el subdirectorio `build\tests`:

```powershell
cmake --build build\tests --config RelWithDebInfo --target tests_project -- /m
```

Para ejecutar las pruebas de este fork (`[misc_tests]`), agrega `libs\` al `PATH` para cargar las DLLs necesarias (`assimp`, etc.):

```powershell
$env:PATH = "$PWD\libs;$env:PATH"
.\build\tests\RelWithDebInfo\tests_project.exe "[misc_tests]"
```

Los casos unitarios del fork se encuentran al final de [tests/misc_tests.cpp](../../tests/misc_tests.cpp) y validan:
- Reclutamiento con Manpower, costes tecnológicos, sobre-extensión, fatiga de guerra, sobre-límite de fuerza y piso demográfico.
- Ocupación total y escalado de infamia de anexión.
- Reducción de `-50%` de `machine_parts` en fábricas iniciales, evaluación fiscal desesperada de la IA, ciclo diario de contratos bilaterales + cancelación por guerra y bloqueo de proveedor militar estratégico.

---

## 4. Compilación `Release` y despliegue en tu carpeta del juego

Cuando estés listo para jugar o armar un `.zip` multijugador, compila **ambos** ejecutables en `Release`:

```powershell
cmake --build build --config Release --target Alice -- /m
cmake --build build\Launcher --config Release --target launch_alice -- /m
```

> [!NOTE]
> `launch_alice.exe` embebe archivos de interfaz como `assets/alice.gui` y construye los archivos de escenario. Si cambias `assets/alice.gui` o `dcon_generated.txt`, **es obligatorio compilar tanto `Alice` como `launch_alice`**.

Copia al directorio de tu instalación de Victoria 2 (por ejemplo `C:\Users\tomas\Desktop\Victoria2HeartDarkness`):

```powershell
$dest = "C:\Users\tomas\Desktop\Victoria2HeartDarkness"
Copy-Item "build\Release\Alice.exe" "$dest\Alice.exe" -Force
Copy-Item "build\Launcher\Release\launch_alice.exe" "$dest\launch_alice.exe" -Force
Copy-Item "assets\alice.gui" "$dest\assets\alice.gui" -Force
```

Después de copiar los archivos, ejecuta `launch_alice.exe` y **regenera el escenario** antes de abrir una partida nueva.
