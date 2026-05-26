# Plan IA — Jetson Nano HVAC Edge Intelligence
**Fecha:** 2026-05-13  
**Estado:** Pendiente de implementación  
**Prioridad:** Después de SaaS Laravel fase 1

---

## Concepto

El Jetson Nano tiene GPU Maxwell 128 núcleos CUDA + soporte TensorRT.
Aprovechar esa capacidad para añadir inteligencia al sistema HVAC en el edge,
sin depender de la nube para inferencia.

---

## Funcionalidades planificadas

### Fase 1 — Detección de Anomalías ⭐ (mayor valor inmediato)
Modelo que aprende el comportamiento "normal" de cada equipo y dispara alerta
cuando detecta patrones fuera de lo común — antes de que falle.

**Ejemplo:**
```
Temperatura normal compresor A: 18-24°C en horario 8am-6pm
→ Modelo detecta 31°C a las 2pm → ALERTA: anomalía probable falla
```

- **Algoritmo:** Isolation Forest (scikit-learn) o Autoencoder LSTM ligero
- **Datos necesarios:** 2-4 semanas de lecturas normales para entrenar
- **Hardware requerido:** Solo lo que ya existe (SLORA001 + Jetson)

---

### Fase 2 — Perfil de Comportamiento por Equipo
Aprende el patrón diario/semanal normal de cada equipo HVAC.

**Ejemplo:**
```
Lunes-Viernes: temperatura baja 6am, sube 6pm
Fin de semana: equipo casi inactivo
→ Si detecta actividad inusual un domingo → alerta
```

- **Algoritmo:** Clustering K-Means + modelos de series de tiempo
- **Datos necesarios:** 4+ semanas de histórico

---

### Fase 3 — Mantenimiento Predictivo
Analiza tendencias para predecir cuándo un equipo necesitará mantenimiento.

**Ejemplo:**
```
Tendencia: temperatura sube 0.3°C/semana en los últimos 30 días
→ Predicción: falla probable en ~3 semanas → generar orden de servicio
```

- **Algoritmo:** Prophet (Facebook) o regresión LSTM
- **Output:** Fecha estimada de mantenimiento por nodo en dashboard

---

### Fase 4 — Optimización de Energía
Correlaciona temperatura exterior, hora del día y consumo eléctrico.
Sugiere setpoints óptimos para reducir gasto energético.

- **Requiere:** Sensor de corriente ACS712 — SLORA002 (ya planeado)
- **Algoritmo:** Regresión + reinforcement learning básico

---

## Arquitectura

```
SLORA001/002/003 → LoRa → Gateway → Jetson Nano
                                         ↓
                              Python AI Engine (local)
                              - Isolation Forest (anomalías)
                              - LSTM (predicción)
                              - Corre en GPU Maxwell (TensorRT)
                                         ↓
                         Resultado → InfluxDB → Grafana
                         Alertas → MQTT → SaaS API → email cliente
```

---

## Stack tecnológico

| Componente | Tecnología |
|---|---|
| Runtime IA | Python 3.8+ en Jetson |
| Anomalías | scikit-learn (Isolation Forest) |
| Series de tiempo | Facebook Prophet o LSTM PyTorch |
| Aceleración GPU | TensorRT / ONNX Runtime |
| Datos fuente | InfluxDB `dataserv` measurement `sensor` |
| Output | InfluxDB (scores) + MQTT (alertas) |

---

## Prerequisitos antes de implementar

- [ ] SaaS Laravel fase 1 operativo (API ingesta + dashboard)
- [ ] SLORA002 flasheado (corriente ACS712) — para fase 4
- [ ] Mínimo 2 semanas de datos históricos continuos en InfluxDB
- [ ] Python 3.8+ con pip instalado en Jetson
- [ ] Verificar CUDA disponible: `nvcc --version` en Jetson

---

## Orden de implementación

| Fase | Funcionalidad | Complejidad | Valor de negocio |
|---|---|---|---|
| 1 | Detección de anomalías | Media | Muy alto |
| 2 | Perfil de comportamiento | Media | Alto |
| 3 | Mantenimiento predictivo | Alta | Muy alto |
| 4 | Optimización energética | Alta | Alto |

---

## Valor para el SaaS

Las funcionalidades de IA pueden ser un diferenciador en los planes:

| Plan | IA incluida |
|---|---|
| Básico | Sin IA |
| Profesional | Detección de anomalías |
| Enterprise | Anomalías + predictivo + optimización energética |
