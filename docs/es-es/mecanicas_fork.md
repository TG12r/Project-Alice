# Mecánicas y cambios del fork

Esta guía resume todas las mecánicas modificadas o añadidas en este fork respecto a Project Alice original, tanto para jugadores como para ajustar balance.

---

## 1. Sistema de Manpower y Reclutamiento

El reclutamiento de tropas terrestres ya no depende exclusivamente de que exista una POP de soldados individual lo suficientemente grande en una provincia aislada: ahora opera sobre un **pool nacional de Manpower** visible en la barra superior (al pasar el cursor se muestra el detalle de ganancia mensual, capacidad reclutable y penalizaciones activas).

### Cómo se calcula tu Manpower

- **Pool máximo (`max_manpower`)**: suma la contribución poblacional de todas tus provincias propias (con un mínimo nacional garantizado de **2,000**; al iniciar partida el pool comienza al **50%**):

| Tipo de provincia | Población general | Bono adicional de POPs `soldiers` |
| :--- | :--- | :--- |
| **Core nacional** | `2.5%` | `+50%` |
| **No-core propia** | `1.0%` | `+25%` |
| **Colonia** | `0.3%` | `+15%` |

- **Ganancia mensual (`monthly_manpower_gain`)**:
  ```text
  (max_manpower / 180) * (0.4 + 1.1 * gasto_defensa) * mult_rotacion * mult_fatiga_guerra
  ```
  - Con `0%` de gasto militar recuperas el mínimo base (`0.4x`); al `100%` llegas a `1.5x`.
  - **Rotación de ejército permanente**: al pasar del `50%` al `100%` de tu capacidad reclutable, la ganancia mensual se reduce gradualmente hasta **`-40%`** (`0.60x`).
  - **Fatiga de guerra (`war_exhaustion`)**: reduce linealmente la ganancia mensual desde **`1.0x`** (`0%` fatiga) hasta **`0.15x`** (`100%` fatiga).

### Coste de Manpower y dinero por unidad

La base por regimiento toma el define `pop_min_size_for_regiment` (mínimo `100`, en Victoria 2 base = `1,000`) multiplicado por el rol de la unidad:

| Tipo / Rol de unidad | Multiplicador Manpower | Ejemplo (base 1,000) | Multiplicador base dinero |
| :--- | :--- | :--- | :--- |
| **Irregulares** | `0.80x` | `800` | `0.75x` |
| **Infantería estándar** | `1.00x` | `1,000` | `1.00x` |
| **Infantería de cultura primaria / Guardias** | `1.20x` | `1,200` | `1.25x` |
| **Caballería** | `0.90x` | `900` | `1.00x` |
| **Artillería** | `0.75x` | `750` | `1.00x` |
| **Otro soporte** | `0.65x` | `650` | `1.00x` |
| **Especiales (Tanques / Aviones / Ingenieros)** | `0.60x` | `600` | `1.30x` |

El coste en dinero combina el valor de los bienes requeridos (`max(25, valor_bienes * 0.5)`), el multiplicador por tipo, el **escalado tecnológico** y la **sobre-extensión**:
- **Especialización tecnológica**: conforme tus tecnologías mejoran ataque, defensa y organización frente a los valores base, el coste en dinero escala entre **`1.00x`** y un tope de **`2.25x`**.
- **Drenaje demográfico**: el **`40%`** del manpower gastado al reclutar se descuenta progresivamente de las POPs locales, respetando siempre un piso mínimo de **100 personas por POP** para evitar despoblar provincias por accidente.

### Sobre-extensión y penalizaciones por sobre-límite

Mantener o reclutar un ejército demasiado grande respecto a tu capacidad reclutable nacional activa penalizaciones progresivas:

1. **Durante el reclutamiento (ratio activo + en construcción / capacidad):**
   - `<= 50%`: `1.00x` dinero y `1.00x` manpower.
   - `50%` a `85%`: el dinero sube progresivamente hasta **`1.50x`**.
   - `> 85%`: el dinero sube hasta **`2.50x`** y el manpower requerido hasta **`1.35x`**.
2. **En campaña (ratio activos / capacidad):**
   - **`> 100%`**: el costo de mantenimiento/suministro sube hasta **`3.00x`**.
   - **`> 110%`**: la velocidad de refuerzo baja hasta **`0.50x`** y aparece **deserción mensual adicional** de hasta **`+5.0%`**.

### Interfaz de reclutamiento
- Las unidades aún bloqueadas por tecnología/invención se muestran **deshabilitadas en gris** para que puedas revisar qué requisitos te faltan sin adivinar.
- Mantener **`Shift + clic`** (o inspeccionar el desglose) muestra el detalle de costes entre dinero directo y materiales faltantes cubiertos mediante tesorería.

---

## 2. Anexión total e infamia

Los jugadores humanos pueden justificar y exigir la **anexión total** (`po_annex` con factor de infamia `>= 2.0` y sin restricciones especiales) sobre naciones independientes (no vasallos) al lograr la **ocupación total** de sus provincias (`is_nation_fully_occupied`).

Para equilibrar conquistas de países grandes, la infamia base (`infamy_demand_state * modificador`) se multiplica según el número de estados en naciones civilizadas:

```text
multiplicador_estados = clamp(1.0 + (estados - 1) * 0.35, 1.0, 4.5)
```

- Un país civilizado de 1 estado paga `1.0x`.
- Un país civilizado de 5 estados paga `2.4x`, hasta un tope de **`4.5x`** (desde 11 estados en adelante).

---

## 3. Comercio bilateral y desesperación fiscal de la IA

El sistema económico combina el comercio orgánico por mercados locales/mundial con **contratos bilaterales diarios semi-manuales** (`trade_contract` en DCON, sincronizados en multijugador).

### Funcionamiento de los contratos bilaterales
- Puedes proponer acuerdos de **compra** (*Pedir*) o **venta** (*Ofrecer*) a otro país especificando cantidad diaria (`1` a `100` unidades/día) y un **multiplicador de precio**: **`0.75x`**, **`1.00x`**, **`1.25x`** o **`1.50x`**.
- Cada día el sistema transfiere dinero del comprador al vendedor (`entregado * precio_promedio_vendedor * multiplicador`) y entrega los bienes al stockpile gubernamental del comprador usando el excedente o stockpile del vendedor.
- Cada mes con entregas activas (`> 0.1`), o al instante al completar una transacción puntual (**1 vez**), la relación diplomática entre ambos países sube de forma dinámica (hasta un techo comercial de **`+175`**) según:
  - **Cantidad y valor monetario** entregado.
  - **Generosidad del precio** (`0.50x` a `1.80x`: pagar `1.25x`/`1.50x` al comprar o vender barato a `0.75x` da mayor mejora).
  - **Duración del contrato diario**: escala desde `1.00x` al inicio hasta `2.00x` tras **3 años (1,095 días)** activos.
  - **Bienes militares estratégicos**: `+20%` adicional (topes de `+8.0` en trato único y `+10.0/mes` en contrato diario).
- Los contratos se **cancelan automáticamente** si estalla una guerra o existe embargo entre las partes. Las ofertas pendientes expiran a los **60 días** si no se responden.

### Desesperación fiscal de la IA
Al evaluar una propuesta tuya o al generarte ofertas automáticas cada 15 días (máximo **6 ofertas pendientes** simultáneas hacia cada jugador), cada país IA calcula su índice de **desesperación fiscal (`0%` – `100%`)**:

| Condición fiscal de la IA | Impacto en desesperación |
| :--- | :--- |
| **En bancarrota (`is_bankrupt`)** | `+60%` |
| **Tesoro `< 500`** | `+35%` |
| **Tesoro `< 2,500`** | `+18%` |
| **Tesoro `> 50,000`** | `-20%` (bono de holgura) |
| **Deuda activa** | Hasta `+40%` proporcional a deuda / (tesoro + 5,000) |
| **En guerra** | `+15%` |

La IA evalúa cuatro puntajes (**necesita puntaje total `>= +10.0` para aceptar**, o bloquea inmediatamente si hay guerra/embargo):
1. **Relación y alianzas**: relación diplomática (`0.25 * rel`) más bonos por alianza (`+25`) o esfera compartida/líder (`+15`).
2. **Oferta / Demanda**: si vende, valora si tiene superávit suficiente (`+25` si cubre todo, `-20` si tiene déficit, `-100` si no produce ni tiene stock). Si compra, valora si realmente tiene déficit (`+30` o `+12`, `-35` si no lo necesita).
3. **Precio**: `(multiplicador - 1.0) * 100` al vender (invertido al comprar). Por ejemplo, vender a `0.75x` da `-25` y a `1.25x` da `+25`.
4. **Situación Fiscal**:
   - Cuando una IA está desesperada (`>= 20%`) y **le compras**, recibe hasta **`+45.0`** puntos extra (`desperation * 45`), lo que permite arrancarle contratos baratos (`0.75x`) a cambio de liquidez inmediata.
   - Si intentas **venderle** a una IA desesperada a precio `>= 1.00x`, recibe hasta **`-45.0`** puntos de rechazo.
   - Una IA rica (`tesoro > 50,000`) penaliza en `-15` las ventas por debajo de `1.00x`.

### Bloqueo estratégico militar, mercado interno y fábricas iniciales
- **Puente Estado -> Mercado interno (`Mercado` / `use`)**: cada bien tiene en Trade el interruptor **Guardar** / **Mercado**. En modo **Mercado**, el Estado inyecta diariamente desde su `stockpile` únicamente la cantidad necesaria para cubrir el **déficit real** (`demanda > oferta`) de tus mercados internos para sostener fábricas y POPs, cobrando el precio local en tu tesorería (sin sobre-inyectar para evitar arbitraje).
- **Control anti-exploit en contratos**: la producción diaria exportable de un vendedor se comparte de forma acumulada entre todos sus contratos activos del mismo bien, y los países IA revisan mensualmente (tras 60+ días) y cancelan tratos claramente desfavorables cuando cambia su situación fiscal.
- **Bloqueo estratégico de insumos militares**: para reclutar unidades que consuman **`small_arms`**, **`artillery`**, **`ammunition`**, **`barrels`**, **`tanks`** o **`aeroplanes`**, tu país debe contar con un **proveedor accesible**:
  1. Producción doméstica o stockpile suficiente propio, **o**
  2. Un **contrato bilateral activo** para ese bien sin guerra/embargo, **o**
  3. Un país productor con superávit cuya relación diplomática sea `>= 0` y sin guerra ni embargo.
  > Si no existe ningún proveedor accesible, la construcción militar queda bloqueada aunque tengas todo el dinero del mundo en la tesorería.
- **Fábricas iniciales más accesibles**: las fábricas disponibles desde el inicio (`is_available_from_start`) reciben una **reducción del 50% en su costo de `machine_parts`** al construirse (no aplica a mejoras/refits ni a fábricas avanzadas desbloqueadas posteriormente).

### Nueva interfaz de Comercio
La pantalla principal de Comercio incluye:
- **4 pestañas inferiores**:
  1. **Mi Mercado**: precios, producción, consumo, stockpile y necesidades por bien de tu país.
  2. **Mercado Mundial**: precios globales, oferta/demanda total y desglose global RGO/artesanos/fábricas.
  3. **Contratos**: lista de contratos bilaterales activos con acumulado **Total entregado**, entrega diaria de hoy y botón **Cancelar**.
  4. **Ofertas (N)**: propuestas entrantes de la IA o de otros jugadores con **Aceptar** / **Rechazar** (y **Retirar** en propuestas salientes MP).
- **Panel lateral de detalle**: muestra contratos activos del bien, alerta de proveedor militar si es bien estratégico, botones **Comprar / Pedir** y **Vender / Ofrecer**, **Ver Productores** y **Panel Avanzado** (mantiene acceso al *trade dashboard* detallado de Project Alice).
- **Pop-up bilateral de negociación**: tabla real ordenable por columnas (`Pais`, `Prod/Dem`, `Balance`, `Stock`, `Rel`, `Fiscal`, `Decision`) donde alternas **Comprar** / **Vender**, ajustas cantidad (`-5` a `+5`) y multiplicador (`0.75x`–`1.50x`), consultas tooltips de puntuación de IA y eliges entre **Comprar/Vender 1 vez** (transacción puntual inmediata sin contrato diario) o **Pedir/Ofrecer Diario** (contrato recurrente).

---

## 5. Paz Dinámica (`v2.2-peace`)

Los tratados de paz se integran directamente con los **contratos bilaterales** y el **Manpower nacional**, mediante el panel **Cláusulas Dinámicas** dentro de la ventana de paz (sin requerir modificar `common/cb_types.txt`):

### Tributo forzado de recursos (`+15 Warscore`, `0 Infamia`)
- Permite exigir en el tratado de paz un recurso que produzca el perdedor (entre sus principales bienes producidos).
- Al aceptarse la paz, crea automáticamente un contrato bilateral forzado (`is_reparation = true`) por el **25% de la producción diaria** del perdedor (acotado entre `2.0` y `40.0` u/día) a precio **`0.00x` (gratis)** durante `reparations_years` (5 años).
- **Reglas del tributo**:
  - El **perdedor no puede cancelarlo** hasta que expire (en **Trade → Contratos** aparece `[TRIBUTO -]` con botón `Bloqueado`).
  - El **ganador sí puede perdonarlo** anticipadamente (`Perdonar`, sin penalización de relaciones).
  - Ni los embargos ni la revisión mensual de la IA rompen el tributo; solo se cancela si estalla una nueva guerra o al expirar la fecha límite.
  - No incrementa relaciones diplomáticas.

### Desmilitarización real conectada a Manpower (`+25 Warscore`, `0 Infamia`)
- Seleccionable directamente en la ventana de paz (`Desarme (+25 WS)`) y aplicada también a cualquier objetivo clásico con `po_disarmament`.
- Además de cancelar reclutamientos y disolver la fracción habitual de ejércitos, **recorta el 50% del Manpower actual**, limita el **Manpower máximo al 50%** y reduce la **recuperación mensual en -60%** durante los 5 años de desarme.
- El tooltip de **Manpower** en la barra superior muestra la fecha de fin del desarme y la penalización activa.

### Relajación de jingoísmo por Warscore
- Al añadir objetivos de guerra (`add_war_goal`), el requisito de jingoísmo se adapta al Warscore actual contra el objetivo:
  - **`< 25%` Warscore**: requisito normal de jingoísmo.
  - **`25%` a `50%` Warscore**: baja linealmente desde el `50%` hasta `0%`.
  - **`>= 50%` Warscore**: **sin requisito de jingoísmo** (mantiene el costo habitual de puntos diplomáticos e infamia).

> **Compatibilidad**: `v2.2-peace` amplía `peace_offer` y `trade_contract` en DCON y añade `alice_dynamic_peace_panel` en `assets/alice.gui`, incrementando `save_file_version` a `46`. Es necesario regenerar escenario en `launch_alice.exe` al actualizar.
