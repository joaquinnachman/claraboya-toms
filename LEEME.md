# Claraboya Toms

Plugin VST3 para Cubase (Windows). Deja los golpes de cada tom con su cola y silencia el resto. No mira el volumen general: busca la nota del tom, encuentra dónde arranca el ataque y espera a que la nota se apague.

## Uso

1. Poné el plugin como **primer insert** en cada pista de tom, antes del EQ y del compresor. Dejalas en el mismo grupo (viene en A).
2. En cada una tocá **APRENDER**, dale play a una parte con golpes de ese tom y un poco de groove, y tocá **LISTO**. Encuentra la nota y el umbral.
3. Pasá el tema. En rojo queda, en gris se silencia. **ESCUCHAR LO QUE SACA** sirve para controlar que no se vaya ningún golpe. Apagalo al terminar.

Para dejarlo como eventos cortados: Edición > Render in Place, y después Audio > Avanzado > Detectar silencio con el umbral en -70 dB.

## Controles

- **Golpes suaves:** busca golpes por debajo del umbral, comparando con los otros toms del grupo. Necesita el plugin en las otras pistas y el tema en play.
- **Previo / Cola / Fundido:** cuánto abre antes, cuánto deja sonar y cómo cierra.
- **Reducción:** todo a la izquierda es silencio absoluto. Si no, baja esos dB.

## Para tener en cuenta

- Agrega 150 ms de latencia, que Cubase compensa. Es para mezclar, no para grabar monitoreando.
- En Procesado offline directo cada tom se procesa solo, sin compararse con los otros.
- Un golpe muy suave pegado a un bombo o redoblante fuerte se puede perder.

## Actualizaciones

Al abrirse consulta si hay una versión nueva y ofrece instalarla. El instalador se verifica con SHA-256.

## Código

JUCE 8.0.9. Pruebas: `cmake -B build -DCLARABOYA_BUILD_TESTS=ON`. No subir audio de clientes a este repositorio.

Privacidad: PRIVACIDAD.md · Términos: TERMINOS.md · Claraboya Estudio
