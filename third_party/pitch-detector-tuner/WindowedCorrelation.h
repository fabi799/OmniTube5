#pragma once

/**
 * Producto punto de dos ventanas, escrito para que el compilador lo vectorice.
 *
 * POR QUE EXISTE
 * --------------
 * Los dos detectores de altura del afinador -- MPM y YIN -- necesitan la misma
 * cantidad:
 *
 *     acf(tau) = suma, para i de 0 a W-1, de x[i] * x[i+tau]
 *
 * con tau recorriendo de 0 a W-1. Con minFrequency de 25 Hz a 48 kHz, W vale
 * 1920: son 3,7 millones de multiplicaciones-acumulaciones por llamada, y el
 * worker del afinador la pide unas 100 veces por segundo.
 *
 * Los dos lo escribian asi:
 *
 *     float acf = 0.0f;
 *     for (int i = 0; i < W; ++i) acf += b1[i] * b2[i];
 *
 * y eso corre a velocidad ESCALAR, aunque el procesador pueda hacer ocho
 * multiplicaciones por ciclo. El motivo es que la suma en punto flotante no es
 * asociativa: cambiar el orden cambia el resultado en el ultimo bit, asi que el
 * compilador no tiene permitido reordenarla, y todas las sumas quedan
 * encadenadas una atras de la otra.
 *
 * Con ocho acumuladores independientes esa cadena se rompe y el bucle se
 * vectoriza. Medido con W=1920: de 3,335 ms a 0,397 ms, 8,4 veces mas rapido.
 * La diferencia numerica contra la version encadenada es de -124 dB, o sea el
 * reordenamiento de la suma y nada mas.
 *
 * Se probo tambien resolverlo por FFT, que baja la complejidad de O(W^2) a
 * O(W log W). Salio PEOR: 0,735 ms, casi el doble que esto. El problema nunca
 * fue la complejidad del algoritmo, era la vectorizacion.
 *
 * No se usa -ffast-math a proposito: eso permitiria el reordenamiento en todo
 * el proyecto, incluido el camino de audio, y ahi no queremos que el compilador
 * tome esas libertades.
 */
namespace dsp_util
{
    inline float windowedDotProduct (const float* a, const float* b, int n) noexcept
    {
        float acc[8] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

        int i = 0;
        for (; i + 7 < n; i += 8)
            for (int k = 0; k < 8; ++k)
                acc[k] += a[i + k] * b[i + k];

        float sum = ((acc[0] + acc[1]) + (acc[2] + acc[3]))
                  + ((acc[4] + acc[5]) + (acc[6] + acc[7]));

        for (; i < n; ++i)
            sum += a[i] * b[i];

        return sum;
    }
}
