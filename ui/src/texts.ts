// Textos de la interfaz en los dos idiomas. La clave es el texto original (plantilla o racks.json), que nunca cambia:
// ids, estados y presets guardados no dependen del idioma. "equipo/TEXTO" gana sobre "TEXTO" en ese equipo.
// Lo que no aparece aqui (HPF, VU, DRIVE, REVERB...) se escribe igual en los dos idiomas.

/** Original en espanol -> ingles. */
export const EN: Record<string, string> = {
  // tipos (racks.json)
  'COMPRESOR': 'COMPRESSOR', 'LIMITADOR': 'LIMITER', 'AFINADOR': 'TUNER', 'MULTIBANDA': 'MULTIBAND', 'EQ DINÁMICO': 'DYNAMIC EQ',
  'SATURACIÓN': 'SATURATION', 'TRANSIENTES': 'TRANSIENTS', 'IMAGEN ESTÉREO': 'STEREO IMAGE', 'MODULACIÓN': 'MODULATION', 'DOBLADOR': 'DOUBLER',
  'OCTAVADOR': 'OCTAVER', 'REPARACIÓN': 'REPAIR', 'AFINACIÓN': 'PITCH', 'ARMONIZADOR': 'HARMONIZER', 'FILTRO / WAH': 'FILTER / WAH', 'EXCITADOR': 'EXCITER',
  // categorias de la biblioteca
  'DINÁMICA': 'DYNAMICS', 'EQ Y FILTROS': 'EQ & FILTERS', 'SATURACIÓN Y REALCE': 'SATURATION & ENHANCE', 'AMPS Y DRIVE': 'AMPS & DRIVE',
  'REVERB Y DELAY': 'REVERB & DELAY', 'AFINACIÓN Y VOZ': 'PITCH & VOICE', 'UTILIDADES': 'UTILITIES',
  // plantillas del host, Prism y Equinox
  'Arrastra un rack a la cadena, o haz clic para insertarlo después del seleccionado.': 'Drag a rack into the chain, or click to insert it after the selected one.',
  'QUITAR': 'REMOVE', 'Clic en un cuadro para verlo arriba': 'Click a tile to see it above',
  'Bypass del rack seleccionado': 'Bypass the selected rack', 'Dividir la señal en dos caminos': 'Split the signal into two paths',
  'CAMINO A': 'PATH A', 'CAMINO B': 'PATH B', 'MODO': 'MODE', 'BANDA': 'BAND'
};

/** Original en ingles -> espanol. */
export const ES: Record<string, string> = {
  // tipos (racks.json)
  'NOISE GATE': 'PUERTA DE RUIDO', 'PREAMP': 'PREVIO', 'UTILITY': 'UTILIDAD', 'LOUDNESS': 'SONORIDAD', 'CLIPPER': 'RECORTADOR',
  'SPLITTER': 'DIVISOR', 'A/B MIXER': 'MEZCLADOR A/B', 'A/B SPLITTER': 'DIVISOR A/B',
  // rotulo grande de cada equipo
  'MODULATION': 'MODULACIÓN', 'TRANSIENT SHAPER': 'MODELADOR DE TRANSIENTES', 'STUDIO REVERB': 'REVERB DE ESTUDIO', 'TAPE & SATURATION': 'CINTA Y SATURACIÓN',
  'AMP MODELER': 'MODELADOR DE AMPLIS', 'DOUBLER': 'DOBLADOR', 'PARAMETRIC EQ': 'EQ PARAMÉTRICO', 'PITCH CORRECTION': 'CORRECCIÓN DE AFINACIÓN',
  'BUS COMPRESSOR': 'COMPRESOR DE BUS', 'TUNER': 'AFINADOR', 'MULTIBAND DYNAMICS': 'DINÁMICA MULTIBANDA', 'RESTORATION': 'RESTAURACIÓN',
  'STEREO IMAGER': 'IMAGEN ESTÉREO', 'DYNAMIC EQ': 'EQ DINÁMICO', 'ENVELOPE FILTER': 'FILTRO DE ENVOLVENTE', 'EXCITER': 'EXCITADOR',
  'TAPE DELAY': 'DELAY DE CINTA', 'OCTAVER': 'OCTAVADOR', 'HARMONIZER': 'ARMONIZADOR', 'DRIVE PEDAL': 'PEDAL DE DRIVE', 'LIMITER': 'LIMITADOR',
  // medidores y secciones
  'METER': 'MEDIDOR', 'IN': 'ENT', 'OUT': 'SAL', 'GAIN RED.': 'REDUCCIÓN', 'GAIN REDUCTION': 'REDUCCIÓN', 'TRANSIENT': 'TRANSIENTE', 'CLIPPING': 'RECORTE',
  'INTEGRATED': 'INTEGRADA', 'SHORT-TERM': 'CORTO PLAZO', 'TRUE PEAK': 'PICO REAL', 'TARGET': 'OBJETIVO', 'CENTS': 'CENTÉSIMAS', 'NOTE': 'NOTA',
  'FLAT': 'BAJA', 'SHARP': 'ALTA', 'AMP MODEL': 'MODELO DE AMPLI', 'CABINET IR': 'IR DE GABINETE', 'CROSSOVER': 'CRUCE', 'X-OVER': 'CRUCE',
  'INSERT .NAM': 'INSERTA UN .NAM', 'INSERT .WAV': 'INSERTA UN .WAV',
  // perillas e interruptores
  'POWER': 'ENCENDIDO', 'INPUT': 'ENTRADA', 'OUTPUT': 'SALIDA', 'MIX': 'MEZCLA', 'GAIN': 'GANANCIA', 'LEVEL': 'NIVEL', 'TYPE': 'TIPO', 'MODE': 'MODO', 'RANGE': 'RANGO',
  'THRESHOLD': 'UMBRAL', 'THRESH': 'UMBRAL', 'ATTACK': 'ATAQUE', 'RELEASE': 'LIBERACIÓN', 'HOLD': 'RETENCIÓN', 'MAKEUP': 'COMPENSAR', 'KNEE': 'CODO',
  'EXT SC': 'SC EXT', 'EXT KEY': 'KEY EXT', 'CEILING': 'TECHO', 'TRUE PK': 'PICO REAL', 'LINK': 'ENLACE', 'LOOK': 'ANTICIP.', 'FLIP': 'INVERTIR', 'LISTEN': 'ESCUCHAR',
  'LOW': 'GRAVES', 'LO-MID': 'MED-GRAVE', 'HI-MID': 'MED-AGUDO', 'HIGH': 'AGUDOS', 'DYN 1': 'DIN 1', 'DYN 2': 'DIN 2',
  'SHLF': 'MESETA', 'BELL': 'CAMPANA', 'Q HI': 'Q ALTO', 'Q LO': 'Q BAJO', 'EQ IN': 'EQ ACTIVO',
  'PRE-DELAY': 'PRERRETARDO', 'DECAY': 'CAÍDA', 'SIZE': 'TAMAÑO', 'LO CUT': 'CORTE GRAVE', 'HI CUT': 'CORTE AGUDO', 'DAMP': 'AMORTIGUAR', 'WIDTH': 'ANCHO',
  'FREEZE': 'CONGELAR', 'MONO LO': 'GRAVE MONO', 'WET': 'SOLO FX', 'DRY': 'DIRECTO', 'TIME': 'TIEMPO', 'FEEDBACK': 'REALIMENT.', 'TONE': 'TONO', 'SYNC': 'SINCRO',
  'TAPE': 'CINTA', 'BASS': 'GRAVES', 'MID': 'MEDIOS', 'TREBLE': 'AGUDOS', 'PRESENCE': 'PRESENCIA', 'GATE': 'PUERTA', 'BRIGHT': 'BRILLO', 'TIGHT': 'FIRME',
  'MUTE': 'SILENCIO', 'THRU': 'DIRECTO', 'RATE': 'VELOCIDAD', 'DEPTH': 'PROFUNDIDAD', 'STEREO': 'ESTÉREO', 'MONO BASS': 'GRAVE MONO', 'SWAP': 'CRUZAR',
  'RUN': 'MEDIR', 'RESET': 'A CERO', 'FREQ': 'FRECUENCIA', 'BAND': 'BANDA', 'BLEND': 'MEZCLA', 'BUMP': 'REFUERZO', 'HF': 'AGUDOS', 'EMPH': 'ÉNFASIS', 'HISS': 'SISEO',
  'SUSTAIN': 'SOSTÉN', 'SPEED': 'VELOCIDAD', 'CLIP': 'RECORTE', 'DIFF': 'DIFER.', 'SPACE': 'ESPACIO', 'SIDE': 'LADOS', 'SPREAD': 'APERTURA', 'SHAPE': 'FORMA',
  '8 STG': '8 ETAPAS', 'HARM': 'ARMÓNICO', 'SOFT': 'SUAVE', 'HARD': 'DURO', 'OVERS': 'SOBREM.', 'MATCH': 'IGUALAR', 'DETUNE': 'DESAFINAR', '4 VOX': '4 VOCES', 'HUMAN': 'HUMANO',
  'MID+': 'MEDIOS+', 'SQUARE': 'CUADRADA', 'REDUCTION': 'REDUCCIÓN', 'SENS': 'SENSIBILIDAD', 'SMOOTH': 'SUAVIZAR', 'HUM': 'ZUMBIDO', 'HARMONICS': 'ARMÓNICOS',
  'RETUNE': 'REAFINAR', 'HUMANIZE': 'HUMANIZAR', 'AMOUNT': 'CANTIDAD', 'TRANSPOSE': 'TRANSPORTE', 'A4 REF': 'REF. LA4', 'PITCH': 'AFINACIÓN', 'FORMANT': 'FORMANTE',
  'FINE': 'FINO', 'VOICE 2': 'VOZ 2', 'LEVEL 2': 'NIVEL 2', 'GLIDE': 'PORTAMENTO', 'KEEP FMT': 'MANTENER', 'HQ': 'ALTA CAL.', 'WIDE': 'ANCHO', 'RESO': 'RESONANCIA',
  'LP': 'PASABAJOS', 'TUNE': 'SINTONÍA', 'AIR': 'AIRE', 'SLOPE': 'PENDIENTE', 'INPUT TRIM': 'AJUSTE ENT.', 'SEND A': 'ENVÍO A', 'SEND B': 'ENVÍO B',
  'SEND A LEVEL': 'NIVEL DE ENVÍO A', 'SEND B LEVEL': 'NIVEL DE ENVÍO B', 'ALIGN': 'ALINEAR', 'HEEL': 'TALÓN', 'TOE': 'PUNTA',
  // posiciones de selectores
  'ROOM': 'SALA', 'PLATE': 'PLACA', 'HALL': 'SALÓN', 'SPLIT': 'DIVIDIR', 'FAST': 'RÁPIDA', 'SLOW': 'LENTA', 'TUBE': 'VÁLVULA', 'IRON': 'HIERRO', 'FULL': 'COMPLETA',
  'TREMOLO': 'TRÉMOLO', 'EVEN': 'PARES', 'ODD': 'IMPARES', 'VOICE': 'VOZ',
  'LOW SHELF': 'MESETA GRAVE', 'HIGH SHELF': 'MESETA AGUDA', 'LOW CUT': 'CORTE GRAVE', 'HIGH CUT': 'CORTE AGUDO', 'NOTCH': 'MUESCA', 'BAND PASS': 'PASABANDA', 'TILT': 'INCLINACIÓN',
  'LEFT': 'IZQUIERDO', 'RIGHT': 'DERECHO', 'SIN': 'SEN', 'SQR': 'CUA', 'CHR': 'CROM', 'GTR': 'GUIT',
  // la misma palabra significa otra cosa en estos equipos
  'dusk/WIDE': 'ANCHA', 'dusk/SPLIT': 'DIVID.', 'prism/FULL': 'TOTAL', 'comet/TRANSIENT SHAPER': 'TRANSIENTES', 'quasar/FREQ': 'FREC.', 'quasar/RATE': 'RITMO', 'gemini/DELAY': 'RETARDO', 'meridian/BASS': 'BAJO', 'umbra/BASS': 'BAJO', 'umbra/HIGH': 'AGUDO', 'sirius/MIX': 'AMBOS',
  'pulsar/MID': 'CENTRO', 'lyra/LOW': 'GRAVE', 'lyra/MID': 'MEDIO', 'lyra/HIGH': 'AGUDO', 'eclipse/HOLD': 'RETENER', 'parallax/OUT': 'SAL', 'prism/LEVEL': 'NIVEL',
  // textos para lectores de pantalla
  'Power': 'Encendido', 'Output VU meter': 'Vúmetro de salida', 'Digital output meter': 'Medidor digital de salida', 'Meter type: VU or LED': 'Tipo de medidor: VU o LED',
  'Input VU meter': 'Vúmetro de entrada', 'Digital input meter': 'Medidor digital de entrada', 'Output level meter': 'Medidor de nivel de salida',
  'Gain reduction meter': 'Medidor de reducción de ganancia', 'Digital gain reduction meter': 'Medidor digital de reducción de ganancia',
  'Digital gain reduction and output meter': 'Medidor digital de reducción de ganancia y salida',
  'Transient change meter': 'Medidor de cambio de transientes', 'Digital transient change meter': 'Medidor digital de cambio de transientes',
  'Clipping meter': 'Medidor de recorte', 'Digital clipping meter': 'Medidor digital de recorte', 'EQ in': 'EQ activo', 'Side listen': 'Escuchar los lados',
  'Momentary loudness meter': 'Medidor de sonoridad momentánea', 'Short-term loudness meter': 'Medidor de sonoridad a corto plazo', 'Phase correlation meter': 'Medidor de correlación de fase',
  'Digital loudness: integrated -14.2 LUFS, true peak -1.1 dBTP, range 6.4 LU': 'Medidor digital de sonoridad', 'Tuner needle, cents': 'Aguja del afinador, en centésimas',
  'Digital tuner: E, plus 3 cents': 'Afinador digital', 'Note lamps: E lit': 'Luces de nota', 'Low pass': 'Pasabajos', 'Keep formant': 'Mantener el formante',
  'Low band shelf or bell': 'Banda de graves: meseta o campana', 'High band shelf or bell': 'Banda de agudos: meseta o campana',
  'Low-mid Q high or low': 'Medios graves: Q alto o bajo', 'High-mid Q high or low': 'Medios agudos: Q alto o bajo',
  'Low band solo': 'Solo de graves', 'Low-mid band solo': 'Solo de medios graves', 'High-mid band solo': 'Solo de medios agudos', 'High band solo': 'Solo de agudos'
};

/** Textos en ingles de las plantillas con un valor de ejemplo del prototipo: en los dos idiomas se lee sin el ejemplo. */
export const EN_FIX: Record<string, string> = {
  'Digital loudness: integrated -14.2 LUFS, true peak -1.1 dBTP, range 6.4 LU': 'Digital loudness meter',
  'Digital tuner: E, plus 3 cents': 'Digital tuner', 'Note lamps: E lit': 'Note lamps'
};

/** Errores de Flare (llegan de C++ en espanol, sin tildes). */
export const FLARE_ERR: Record<string, [string, string]> = {
  'ARCHIVO .NAM ILEGIBLE': ['UNREADABLE .NAM FILE', 'ARCHIVO .NAM ILEGIBLE'], 'ARQUITECTURA NAM NO SOPORTADA': ['UNSUPPORTED NAM ARCHITECTURE', 'ARQUITECTURA NAM NO SOPORTADA'],
  'MODELO NAM INVALIDO': ['INVALID NAM MODEL', 'MODELO NAM INVÁLIDO'], 'NAM NO DISPONIBLE EN ESTA COMPILACION': ['NAM NOT AVAILABLE IN THIS BUILD', 'NAM NO DISPONIBLE EN ESTA COMPILACIÓN'],
  'ARCHIVO DE IR INVALIDO': ['INVALID IR FILE', 'ARCHIVO DE IR INVÁLIDO']
};

/** Nombres de los presets de fabrica: [ingles, espanol]. El nombre guardado en sesiones y archivos es siempre la clave. */
export const PRESETS: Record<string, [string, string]> = {
  // cadenas
  'CRUNCH LEAD · DOBLE CAMINO': ['CRUNCH LEAD · DUAL PATH', 'CRUNCH LEAD · DOBLE CAMINO'], 'MIX BUS': ['MIX BUS', 'BUS DE MEZCLA'], 'VOZ': ['VOCALS', 'VOZ'], 'MASTER': ['MASTER', 'MÁSTER'],
  'LIMPIO A/B': ['CLEAN A/B', 'LIMPIO A/B'], 'MASTER MODERNO': ['MODERN MASTER', 'MÁSTER MODERNO'], 'VOZ PRO': ['VOCALS PRO', 'VOZ PRO'], 'BATERIA': ['DRUMS', 'BATERÍA'],
  'BAJO MULTIBANDA': ['MULTIBAND BASS', 'BAJO MULTIBANDA'],
  // solstice, zenith, horizon
  'GLUE DE BUS': ['BUS GLUE', 'PEGAMENTO DE BUS'], 'BOMBO Y CAJA': ['KICK & SNARE', 'BOMBO Y CAJA'], 'PARALELO NY': ['NY PARALLEL', 'PARALELO NY'], 'VOZ SUAVE': ['SMOOTH VOCALS', 'VOZ SUAVE'],
  'MASTER SUTIL': ['SUBTLE MASTER', 'MÁSTER SUTIL'], 'TRANSPARENTE': ['TRANSPARENT', 'TRANSPARENTE'], 'ALTO VOLUMEN': ['LOUD', 'ALTO VOLUMEN'], 'SEGURIDAD': ['SAFETY', 'SEGURIDAD'],
  'VOZ PRESENTE': ['PRESENT VOCALS', 'VOZ PRESENTE'], 'BOMBO': ['KICK', 'BOMBO'], 'BRILLO DE MEZCLA': ['MIX SHINE', 'BRILLO DE MEZCLA'], 'GUITARRA LIMPIA': ['CLEAN GUITAR', 'GUITARRA LIMPIA'],
  // corona, twilight, eclipse, flare
  'SALA PEQUEÑA': ['SMALL ROOM', 'SALA PEQUEÑA'], 'PLACA DE VOZ': ['VOCAL PLATE', 'PLACA DE VOZ'], 'CATEDRAL': ['CATHEDRAL', 'CATEDRAL'], 'AMBIENTE': ['AMBIENCE', 'AMBIENTE'],
  'CORCHEA': ['EIGHTH NOTE', 'CORCHEA'], 'CORCHEA CON PUNTILLO': ['DOTTED EIGHTH', 'CORCHEA CON PUNTILLO'], 'ECO DE CINTA': ['TAPE ECHO', 'ECO DE CINTA'],
  'RUIDO DE GUITARRA': ['GUITAR NOISE', 'RUIDO DE GUITARRA'], 'EXPANSOR SUAVE': ['SOFT EXPANDER', 'EXPANSOR SUAVE'],
  'LIMPIO': ['CLEAN', 'LIMPIO'], 'ALTA GANANCIA': ['HIGH GAIN', 'ALTA GANANCIA'],
  // meridian, aurora, halo, lumen, dusk
  'GUITARRA 440': ['GUITAR 440', 'GUITARRA 440'], 'BAJO': ['BASS', 'BAJO'], 'CROMATICO 442': ['CHROMATIC 442', 'CROMÁTICO 442'], 'CHORUS CLASICO': ['CLASSIC CHORUS', 'CHORUS CLÁSICO'],
  'PHASER LENTO': ['SLOW PHASER', 'PHASER LENTO'], 'FLANGER JET': ['JET FLANGER', 'FLANGER JET'], 'TREMOLO': ['TREMOLO', 'TRÉMOLO'],
  'MONO COMPATIBLE': ['MONO COMPATIBLE', 'COMPATIBLE CON MONO'], 'ESTEREO ANCHO': ['WIDE STEREO', 'ESTÉREO ANCHO'], 'INVERTIR FASE L': ['FLIP PHASE L', 'INVERTIR FASE L'],
  'VOZ AGUDA': ['HIGH VOICE', 'VOZ AGUDA'], 'PLATILLOS': ['CYMBALS', 'PLATILLOS'], 'SUAVE': ['SOFT', 'SUAVE'],
  // nebula, pulsar, ember, comet
  'MASTER SUAVE': ['SOFT MASTER', 'MÁSTER SUAVE'], 'CONTROL DE GRAVES': ['LOW END CONTROL', 'CONTROL DE GRAVES'], 'BATERIA PUNCH': ['PUNCHY DRUMS', 'BATERÍA CON PEGADA'],
  'DE-ESSER DINAMICO': ['DYNAMIC DE-ESSER', 'DE-ESSER DINÁMICO'], 'LIMPIEZA DE VOZ': ['VOCAL CLEANUP', 'LIMPIEZA DE VOZ'], 'MASTER TONAL': ['TONAL MASTER', 'MÁSTER TONAL'],
  'GUITARRA ELECTRICA': ['ELECTRIC GUITAR', 'GUITARRA ELÉCTRICA'], 'MID/SIDE ANCHO': ['WIDE MID/SIDE', 'MID/SIDE ANCHO'],
  'CINTA SUAVE': ['SOFT TAPE', 'CINTA SUAVE'], 'CINTA CALIENTE': ['HOT TAPE', 'CINTA CALIENTE'], 'BUS DE BATERIA': ['DRUM BUS', 'BUS DE BATERÍA'], 'VALVULA VOZ': ['VOCAL TUBE', 'VÁLVULA PARA VOZ'],
  'TRANSFORMADOR BAJO': ['BASS TRANSFORMER', 'TRANSFORMADOR PARA BAJO'], 'BOMBO CON PEGADA': ['PUNCHY KICK', 'BOMBO CON PEGADA'], 'CAJA SECA': ['DRY SNARE', 'CAJA SECA'],
  'ROOM ABIERTO': ['OPEN ROOM', 'SALA ABIERTA'], 'GUITARRA ACUSTICA': ['ACOUSTIC GUITAR', 'GUITARRA ACÚSTICA'], 'SUAVIZAR': ['SOFTEN', 'SUAVIZAR'],
  // parallax, orbit, lyra
  'MASTER ANCHO': ['WIDE MASTER', 'MÁSTER ANCHO'], 'BAJO EN MONO': ['MONO BASS', 'BAJO EN MONO'], 'CHEQUEO MONO': ['MONO CHECK', 'PRUEBA EN MONO'], 'SINTE ANCHO': ['WIDE SYNTH', 'SINTE ANCHO'],
  'GUITARRA DOBLADA': ['DOUBLED GUITAR', 'GUITARRA DOBLADA'], 'OVERHEADS CENTRADOS': ['CENTERED OVERHEADS', 'OVERHEADS CENTRADOS'],
  'PHASER 8 ETAPAS': ['8-STAGE PHASER', 'PHASER DE 8 ETAPAS'], 'FLANGER NEGATIVO': ['NEGATIVE FLANGER', 'FLANGER NEGATIVO'], 'TREMOLO VINTAGE': ['VINTAGE TREMOLO', 'TRÉMOLO VINTAGE'],
  'TREMOLO ARMONICO': ['HARMONIC TREMOLO', 'TRÉMOLO ARMÓNICO'], 'RAPIDO': ['FAST', 'RÁPIDO'], 'DO MAYOR': ['C MAJOR', 'DO MAYOR'], 'LA MENOR': ['A MINOR', 'LA MENOR'],
  'SOL MAYOR SUAVE': ['SOFT G MAJOR', 'SOL MAYOR SUAVE'], 'VOZ GRAVE (-12)': ['DEEP VOICE (-12)', 'VOZ GRAVE (-12)'],
  // vega, quasar, sirius
  'DROP -1 (MEDIO TONO)': ['DROP -1 (SEMITONE)', 'DROP -1 (MEDIO TONO)'], 'OCTAVA ABAJO': ['OCTAVE DOWN', 'OCTAVA ABAJO'], '12 CUERDAS': ['12 STRINGS', '12 CUERDAS'],
  'WHAMMY OCTAVA': ['OCTAVE WHAMMY', 'WHAMMY DE OCTAVA'], 'VOZ GRAVE': ['DEEP VOICE', 'VOZ GRAVE'], 'ARDILLA': ['CHIPMUNK', 'ARDILLA'], 'GIGANTE': ['GIANT', 'GIGANTE'],
  'ARMONIA 3RA + 5TA': ['HARMONY 3RD + 5TH', 'ARMONÍA 3RA + 5TA'], 'VOZ DOBLADA': ['DOUBLED VOICE', 'VOZ DOBLADA'], 'WAH CLASICO': ['CLASSIC WAH', 'WAH CLÁSICO'],
  'AUTO-WAH FUNK': ['FUNK AUTO-WAH', 'AUTO-WAH FUNK'], 'ENVELOPE DE BAJO': ['BASS ENVELOPE', 'ENVOLVENTE DE BAJO'], 'ENV HACIA ABAJO': ['ENVELOPE DOWN', 'ENVOLVENTE HACIA ABAJO'],
  'VOZ QUE HABLA': ['TALKING VOICE', 'VOZ QUE HABLA'], 'BARRIDO LENTO': ['SLOW SWEEP', 'BARRIDO LENTO'], 'BRILLO SUAVE': ['SOFT SHINE', 'BRILLO SUAVE'],
  'AIRE DE MASTER': ['MASTER AIR', 'AIRE DE MÁSTER'], 'FILO': ['EDGE', 'FILO'], 'BAJO GORDO': ['FAT BASS', 'BAJO GORDO'], 'BAJO EN PARLANTES CHICOS': ['BASS ON SMALL SPEAKERS', 'BAJO EN PARLANTES CHICOS'],
  // nova, gemini, vulcan, umbra, nimbus
  'MASTER TRANSPARENTE': ['TRANSPARENT MASTER', 'MÁSTER TRANSPARENTE'], 'MASTER FUERTE': ['LOUD MASTER', 'MÁSTER FUERTE'], 'SATURACION SUAVE': ['SOFT SATURATION', 'SATURACIÓN SUAVE'],
  'DOBLE VOZ': ['VOCAL DOUBLE', 'DOBLE VOZ'], 'CORO ANCHO': ['WIDE CHORUS', 'CORO ANCHO'], 'DESAFINADO LO-FI': ['LO-FI DETUNE', 'DESAFINADO LO-FI'],
  'EMPUJE LIMPIO': ['CLEAN BOOST', 'EMPUJE LIMPIO'], 'OVERDRIVE BLUES': ['BLUES OVERDRIVE', 'OVERDRIVE BLUES'], 'DISTORSION METAL': ['METAL DISTORTION', 'DISTORSIÓN METAL'],
  'FUZZ CLASICO': ['CLASSIC FUZZ', 'FUZZ CLÁSICO'], 'FUZZ GASTADO': ['WORN FUZZ', 'FUZZ GASTADO'], 'BAJO SINTE': ['SYNTH BASS', 'BAJO SINTE'], 'ORGANO': ['ORGAN', 'ÓRGANO'],
  'OCTAVA ARRIBA': ['OCTAVE UP', 'OCTAVA ARRIBA'], 'RUIDO SUAVE': ['LIGHT NOISE', 'RUIDO SUAVE'], 'RUIDO FUERTE': ['HEAVY NOISE', 'RUIDO FUERTE'],
  'ZUMBIDO 50 HZ': ['HUM 50 HZ', 'ZUMBIDO 50 HZ'], 'ZUMBIDO 60 HZ': ['HUM 60 HZ', 'ZUMBIDO 60 HZ'], 'LIMPIEZA DE DIALOGO': ['DIALOGUE CLEANUP', 'LIMPIEZA DE DIÁLOGO']
};
/** Cadenas de fabrica (Presets.cpp): las unicas que se traducen en el menu de cadenas. */
export const CHAINS = ['CRUNCH LEAD · DOBLE CAMINO', 'MIX BUS', 'VOZ', 'MASTER', 'LIMPIO A/B', 'MASTER MODERNO', 'VOZ PRO', 'BATERIA', 'BAJO MULTIBANDA'];
