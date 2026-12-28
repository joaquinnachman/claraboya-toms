# Claraboya Toms

Plugin VST3 para Cubase en Windows: deja los golpes de cada tom con su cola y silencia el resto. Es de Joaquín (Claraboya Estudio). Interfaz y textos en castellano rioplatense. Uso: `LEEME.md`.

- Versión: `project(ClaraboyaToms VERSION …)` en `CMakeLists.txt`.
- Lo que falta está en `PENDIENTES.md`. Leerlo antes de empezar y actualizarlo al terminar.
- El repo es **público**.

## Ojo: cada push a `main` publica

`.github/workflows/windows.yml` compila y crea un Release `build-N` con cada push a `main`, y el plugin instalado avisa. **Los commits que solo tocan documentos llevan `[skip ci]` en el mensaje**, para no sacar una versión.

## Cómo está armado

C++ con CMake. JUCE 8.0.9 se baja solo.

- `Source/TomEngine.h`: detección de la nota, el ataque y la cola.
- `Source/PluginProcessor.*`, `PluginEditor.*`, `BrandLook.h`: plugin e interfaz.
- `Source/Updater.*`: aviso y descarga de versiones.
- `installer/`: instalador (Inno Setup). `Tests/`: pruebas. `tools/make_icons.py`: íconos.

## Compilar

El oficial lo arma GitHub Actions en Windows: pruebas, pluginval nivel 8 e instalador. Si algo falla, no publica. Local:

```
cmake -B build -DCLARABOYA_BUILD_TESTS=ON
cmake --build build --config Release
```

## Firmar

No usa clave de firma. El actualizador controla el SHA-256 del instalador.

## Publicar

1. Subir la versión en `CMakeLists.txt`.
2. Commit y push a `main`. Las novedades del Release salen solas de los mensajes de commit desde la versión anterior: escribirlos para el usuario.
3. Esperar a que Actions termine bien. Si en las novedades aparecen renglones con `[skip ci]`, sacarlos editando el Release.
4. Actualizar `PENDIENTES.md` (commit con `[skip ci]`).

## Reglas

- No cambiar `PLUGIN_MANUFACTURER_CODE` (`Clby`), `PLUGIN_CODE` (`CTom`) ni `BUNDLE_ID`: los proyectos viejos dejan de reconocerlo.
- Nunca subir audio de clientes, claves ni contraseñas.
