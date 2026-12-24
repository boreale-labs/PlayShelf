<!-- translated from docs/troubleshooting.md, sha256 0d5cc33f65d4 -->
# Solución de problemas

Qué hacer cuando no se puede leer un catálogo, no se encuentra un servidor, falla una descarga o un juego instalado no arranca, y cómo enviar un informe.

## No se puede leer el catálogo

*No se ha podido leer el catálogo*, con el motivo:

- **el servidor no responde**: comprueba que está encendido y que esta consola está conectada a la red.
- **Sesión no iniciada**: inicia sesión desde la pregunta que hace Pulka o desde el perfil del servidor. Consulta [Emparejamiento](servers.md#emparejamiento).
- **tu sesión se ha cerrado**: el servidor ya no acepta esta consola, porque se quitó allí o su acceso ha caducado. Inicia sesión de nuevo cuando Pulka lo ofrezca.
- **rechazado (la clave del servidor no es la anclada)**: el servidor se reinstaló o recibió otro certificado. Elige *Esta consola › Cerrar sesión* en el perfil del servidor e inicia sesión de nuevo, tras comparar la nueva clave. Consulta [Certificados](servers.md#certificados).
- **otro servidor distinto del que se emparejó**: la dirección responde ahora con otro servidor; compruébalo, o empareja de nuevo.
- **el servidor no habla Lantern**: la dirección no es la de un servidor Lantern. Un servidor de otro tipo necesita un [puente](https://github.com/boreale-labs/lantern-bridge).

**Volver a leer**, bajo el catálogo, lo lee otra vez desde el servidor.

## No se encuentra ningún servidor en la red

*Buscar en esta red* enumera los servidores que responden a una solicitud de descubrimiento en el puerto UDP 47115 (los servidores Lantern lo hacen). Si no se encuentra nada:

- el servidor está apagado, o en otra red distinta de la de la consola (un Wi-Fi de invitados, una subred diferente);
- un cortafuegos en el ordenador del servidor bloquea el puerto UDP 47115;
- el servidor no responde al descubrimiento: añádelo a mano con *Añadir un servidor* y su dirección `https://`.

## Falla una descarga

El paquete dice por qué, con lo que hay que hacer: consulta [Cuando se detiene una descarga](downloads.md#cuando-se-detiene-una-descarga).

## Un juego instalado no arranca

- Faltan sys-patch o sigpatches, o son más antiguos que el firmware de la consola: actualízalos.
- Una actualización o un contenido adicional necesita un firmware más reciente que el de la consola.
- Falta el juego base: una actualización o un contenido adicional solos no arrancan. La página del juego instala lo que falta.

## Faltan nombres o iconos

Un juego conocido solo por el nombre de su archivo toma su nombre y su icono de la base de datos de títulos: *Conexiones › Información de los juegos › Nombres e iconos › Descargar*, y después **Actualizar ahora** de vez en cuando. Una fuente que falla lo dice bajo *Fuentes*, con el motivo. Un icono que sigue faltando viene de Nlib API cuando la consola está conectada y *Iconos y fichas de juego desde Nlib API* está activado; un juego que no conoce solo se vuelve a pedir cuando Pulka se reinicia. Una fuente cuya versión es una fecha de hace más de 45 días muestra *sin actualizar desde hace N días* en su línea: ha dejado de publicar, así que le faltan los nombres de los juegos salidos desde entonces (actualizar no sirve; Nlib API o los nombres del servidor los completan).

## Enviar un informe

*Ayuda e info › Ayuda y diagnóstico*:

- **Exportar un informe de diagnóstico** guarda uno en la tarjeta SD, para adjuntarlo a un informe de error. Nunca contiene el número de serie de la consola. Tampoco las direcciones de los servidores: una marca sustituye a cada una (`<server-1>`, `<server-2>`…), también en el registro que se comparte.
- **Enviar un informe…** lo pone en un gist secreto de tu cuenta de GitHub y muestra su enlace con un código QR.
- Sin ninguna red ni cuenta, el informe puede salir de la consola en forma de fotografías: en modo desarrollador, *Ver el informe de diagnóstico* y después **R** lo muestra como códigos QR (cuatro por página, sin el principio del registro si fueran demasiados). Fotografía todos los códigos, en cualquier orden, y ejecuta `python3 tools/decode_report.py photo1.jpg photo2.jpg …` (necesita `pip install zxing-cpp pillow zstandard`) para recomponer el informe; adjunta el archivo que escribe al informe de error.

Un fallo se guarda como un archivo de fallo, que el siguiente inicio indica y ofrece enviar.

## El registro

*Ayuda e info › Registros e informes* define lo que Pulka anota mientras funciona, en un archivo por inicio dentro de `logs/sessions/` en la tarjeta SD:

- **Nivel registrado**: *Error*, *Advertencia* e *Info* (el predeterminado) se ofrecen siempre. *Depuración* (los pasos, con sus duraciones y códigos) y *Detallado* (cada intercambio y cada valor) aparecen con el modo desarrollador activado; al desactivarlo, el nivel vuelve a *Info*. Un informe de error con Depuración es mucho más fácil de leer.
- **Tamaño de un archivo de registro** (de 256 KB a 2 MB) y **Archivos anteriores conservados** (de 1 a 10): un archivo que alcanza su tamaño se cierra y empieza otro; los más antiguos que superan el número elegido se borran.
- **Informes conservados**, **Borrar informes tras** y **Espacio para informes**: cuántos informes de diagnóstico y archivos de fallo se guardan, por número, antigüedad y tamaño.
- **Abrir el registro de la app** muestra las líneas de este inicio como lo haría una terminal: la hora, una letra para el nivel (en color), el módulo, el texto, lo más reciente abajo. **Y** elige el nivel mostrado, **X** el módulo; el panel lateral busca, sigue las líneas más recientes en directo (y hace pausa), salta al siguiente error, exporta lo que se muestra (en CSV, JSON, XLSX o PDF, en la carpeta `exports/` de Pulka en la tarjeta SD) o lo comparte como gist de GitHub; **A** sobre una línea la muestra entera.

El registro nunca contiene una contraseña, un token ni los parámetros de un enlace.

Volver al [README](../../README.md).
