 /*
 * Filtros.c
 *
 *  Created on: Feb 15, 2025
 *      Author: fmaes
 */
#include "main.h"
#include "filtros.h"
#include <math.h>
#include <stdlib.h>
#include "filtro_iir.h"
//#include "hampel.h"

IFX_PeakingFilter filt;

TFiltro Filtro;


extern adc_type ADCBuffer[MAX_ADC_BUFFER];
extern adc_type TempADCBuffer[MAX_ADC_BUFFER];
extern TBalanço Balanco;

#define LIMITE_ANGULAR 				5.0f  // Grau máximo de desvio aceitável
#define ALFA_SUAVIZACAO 			0.5f  // Peso do novo valor na média suavizada

#define BUTTER_BL_SZ 1
#define BIQUAD_NUM_STAGES 2
#define IIR64

typedef struct {
    float real;
    float imag;
} GoertzelResult;

#define b0		0
#define b1		1
#define b2		2
#define a0		3
#define a1		4
#define a2		5

AngularMovingAverage_t ama_state[2];

void GetAmpli(int init, int fim);

void init_angular_moving_average(AngularMovingAverage_t *ama_handle) {
    if (ama_handle == NULL) {
        return; // Retorna se o ponteiro for nulo
    }
    for (int i = 0; i < MOVING_AVERAGE_WINDOW_SIZE; i++) {
        ama_handle->angles_buffer[i] = 0.0f; // Opcional: zerar o buffer
        ama_handle->values_buffer[i] = 0;
    }
    ama_handle->current_count = 0;
    ama_handle->next_index = 0;
    ama_handle->value_current_count = 0;
    ama_handle->value_next_index = 0;
    ama_handle->OK = 0;
    ama_handle[0].canal = 0;
    ama_handle[1].canal = 1;
}

int32_t add_and_get_int_moving_average(AngularMovingAverage_t *ama_handle, int32_t new_value) {
    if (ama_handle == NULL) {
        return 0; // Retorna 0 se o ponteiro for nulo ou se não houver dados.
    }

    // Adiciona o novo valor ao buffer
    ama_handle->values_buffer[ama_handle->value_next_index] = new_value;

    // Atualiza a contagem e o índice para o buffer circular  ama_handle->canal[1]
//    if (ama_handle->value_current_count < MOVING_AVERAGE_WINDOW_SIZE) {
    if (ama_handle->value_current_count < Bal.QuantMedia[ama_handle->canal]) {
    	ama_handle->value_current_count++;
    }
//    ama_handle->value_next_index = (ama_handle->value_next_index + 1) % MOVING_AVERAGE_WINDOW_SIZE;
    ama_handle->value_next_index = (ama_handle->value_next_index + 1) % Bal.QuantMedia[ama_handle->canal];

    // --- Calcular a Média Aritmética ---
    int32_t sum = 0;
    for (int i = 0; i < ama_handle->value_current_count; i++) {
        sum += ama_handle->values_buffer[i];
    }

    return sum / ama_handle->value_current_count;
}

float add_and_get_angular_moving_average(AngularMovingAverage_t *ama_handle, float new_angle_degrees) {
    if (ama_handle == NULL) {
        return -1.0f; // Retorna erro se o ponteiro for nulo
    }

    // Garante que o novo ângulo esteja no intervalo 0 a 360 graus
    new_angle_degrees = fmodf(new_angle_degrees, 360.0f);
    if (new_angle_degrees < 0) {
        new_angle_degrees += 360.0f;
    }

    // Adiciona o novo ângulo ao buffer
    ama_handle->angles_buffer[ama_handle->next_index] = new_angle_degrees;

    // Atualiza a contagem e o índice
//    if (ama_handle->current_count < MOVING_AVERAGE_WINDOW_SIZE) {
    if (ama_handle->current_count < Bal.QuantMedia[ama_handle->canal]) {
        ama_handle->current_count++;
    }
//    ama_handle->next_index = (ama_handle->next_index + 1) % MOVING_AVERAGE_WINDOW_SIZE;
    ama_handle->next_index = (ama_handle->next_index + 1) % Bal.QuantMedia[ama_handle->canal];

//    if (ama_handle->current_count == MOVING_AVERAGE_WINDOW_SIZE){
    if (ama_handle->current_count == Bal.QuantMedia[ama_handle->canal]){
    	ama_handle->OK = 1;
    }
    // --- Calcular a Média Angular ---
    float sum_sin = 0.0f;
    float sum_cos = 0.0f;

    for (int i = 0; i < ama_handle->current_count; i++) {
        // Converte graus para radianos
        float angle_rad = ama_handle->angles_buffer[i] * (M_PI / 180.0f);

        sum_sin += sinf(angle_rad);
        sum_cos += cosf(angle_rad);
    }

    // Calcula o ângulo médio em radianos usando atan2f
    float mean_angle_rad = atan2f(sum_sin, sum_cos);

    // Converte o ângulo médio de radianos para graus
    float mean_angle_degrees = mean_angle_rad * (180.0f / M_PI);

    // Garante que o resultado esteja no intervalo de 0 a 360 graus
    if (mean_angle_degrees < 0.0f) {
        mean_angle_degrees += 360.0f;
    }

    return mean_angle_degrees;
}

/**
 * sinefit_filter_variable_N
 *
 * Ajuste senoidal iterativo (LS / Gauss-Newton) para estimar componente em freq_this_turn_hz.
 * Compatível com a assinatura original do Goertzel para substituição direta.
 *
 * Retorno:
 *  - result.real = B = A * cos(phi)
 *  - result.imag = -C = A * sin(phi)
 *
 * Observação: o par (real, imag) representa o fasor proporcional a A * e^{j phi}.
 */
GoertzelResult sinefit_filter_variable_N(const adc_type *samples,
                                         int num_samples_this_turn,
                                         float freq_this_turn_hz,
                                         float fixed_sampling_rate_hz)
{
    GoertzelResult result = {0.0f, 0.0f};

    if (samples == NULL ||
        num_samples_this_turn <= 0 ||
        freq_this_turn_hz <= 0.0f ||
        fixed_sampling_rate_hz <= 0.0f) {
        return result;
    }

    const int N = num_samples_this_turn;

    // Estimativa inicial de k e omega (mesma lógica do Goertzel)
    float k_float = (float)N * freq_this_turn_hz / fixed_sampling_rate_hz;
    float omega = 2.0f * (float)M_PI * k_float / (float)N;

    // Parâmetros do iterativo
    const int max_iter = 12;
    const float tol = 1e-6f; // tolerância em rad/s (ajustar conforme necessidade)

    // Buffers temporários (alocações simples em pilha)
    // Se N for grande, considere alocar dinamicamente.
    // Aqui usamos cálculo direto sem armazenar vetores completos para economizar memória.
    for (int iter = 0; iter < max_iter; ++iter) {
        // Somatórios para resolver o sistema 2x2
        double Scc = 0.0;
        double Sss = 0.0;
        double Scs = 0.0;
        double Scx = 0.0;
        double Ssx = 0.0;

        // Primeiro passo: calcular cos(omega*n), sin(omega*n) e somas
        for (int n = 0; n < N; ++n) {
            double angle = omega * (double)n;
            double c = cos(angle);
            double s = sin(angle);
            double x = (double)samples[n];

            Scc += c * c;
            Sss += s * s;
            Scs += c * s;
            Scx += x * c;
            Ssx += x * s;
        }

        // Resolver 2x2: [Scc Scs; Scs Sss] * [B; C] = [Scx; Ssx]
        double det = Scc * Sss - Scs * Scs;
        if (fabs(det) < 1e-12) {
            // Matriz quase singular; abortar e retornar zero
            return result;
        }
        double inv00 =  Sss / det;
        double inv01 = -Scs / det;
        double inv10 = -Scs / det;
        double inv11 =  Scc / det;

        double B = inv00 * Scx + inv01 * Ssx;
        double C = inv10 * Scx + inv11 * Ssx;

        // Calcular resíduos e derivadas para atualizar omega
        double num = 0.0;
        double den = 0.0;
        for (int n = 0; n < N; ++n) {
            double angle = omega * (double)n;
            double c = cos(angle);
            double s = sin(angle);
            double x = (double)samples[n];

            double e = x - (B * c + C * s); // resíduo
            // derivada parcial de e em relação a omega:
            // de/domega = B * n * sin(omega n) - C * n * cos(omega n)
            double g = B * (double)n * s - C * (double)n * c;

            num += e * g;
            den += g * g;
        }

        // Se den muito pequeno, não atualiza omega
        if (den <= 0.0) {
            // convergiu ou sem sensibilidade; aceita B,C atuais
            result.real = (float)B;
            result.imag = (float)(-C); // convenção: imag = -C para fasor A e^{j phi}
            return result;
        }

        double delta_omega = - num / den;

        omega += (float)delta_omega;

        if (fabs(delta_omega) < tol) {
            // convergiu
            result.real = (float)B;
            result.imag = (float)(-C);
            return result;
        }
    }

    // Se chegou aqui, atingiu max_iter; calcular B,C final com omega atual
    // Recompute B,C uma última vez
    {
        double Scc = 0.0;
        double Sss = 0.0;
        double Scs = 0.0;
        double Scx = 0.0;
        double Ssx = 0.0;
        for (int n = 0; n < N; ++n) {
            double angle = omega * (double)n;
            double c = cos(angle);
            double s = sin(angle);
            double x = (double)samples[n];

            Scc += c * c;
            Sss += s * s;
            Scs += c * s;
            Scx += x * c;
            Ssx += x * s;
        }
        double det = Scc * Sss - Scs * Scs;
        if (fabs(det) < 1e-12) {
            return result;
        }
        double inv00 =  Sss / det;
        double inv01 = -Scs / det;
        double inv10 = -Scs / det;
        double inv11 =  Scc / det;

        double B = inv00 * Scx + inv01 * Ssx;
        double C = inv10 * Scx + inv11 * Ssx;

        result.real = (float)B;
        result.imag = (float)(-C);
    }

    return result;
}

GoertzelResult apfft_single_bin_variable_N(const adc_type *samples, int num_samples_this_turn,
				float freq_this_turn_hz, float fixed_sampling_rate_hz)
{
  	 GoertzelResult result = {0.0f, 0.0f};
	 if (samples == NULL || num_samples_this_turn <= 0 || freq_this_turn_hz <= 0.0f ||
				fixed_sampling_rate_hz <= 0.0f)
	 {
		return result;
	 }
	 const int N = num_samples_this_turn;
	 float k_float = (float)N * freq_this_turn_hz / fixed_sampling_rate_hz;
	 float omega = 2.0f * (float)M_PI * k_float / (float)N;
	 float mean = 0.0f;
	 for (int n = 0; n < N; n++) {
		 mean += (float)samples[n];
	 }
	 mean /= (float)N;
	 float acc_real = 0.0f;
	 float acc_imag = 0.0f;
	 for (int n = 0; n < N; n++)
	 {
		 float w = 0.5f * (1.0f - cosf(2.0f * (float)M_PI * (float)n / (float)(N - 1)));
		 float x_ap = ((float)samples[n] - mean) * w;
		 float angle = omega * (float)n;
		 float c = cosf(angle);
		 float s = sinf(angle);
		 acc_real += x_ap * c;
		 acc_imag -= x_ap * s;
	 }
	 acc_real /= (float)N;
	 acc_imag /= (float)N;
	 result.real = acc_real;
	 result.imag = acc_imag;
	 return result;
}





// --- Função do Algoritmo de Goertzel (Adaptada para N Variável) ---
/**
 * @brief Calcula o resultado complexo do algoritmo de Goertzel para uma frequência específica,
 * considerando um número variável de amostras e uma taxa de amostragem fixa.
 *
 * Esta função executa o algoritmo de Goertzel em um buffer de amostras para
 * determinar a componente complexa (Real + Imag) da DFT para o bin da frequência fundamental.
 * Os parâmetros do Goertzel são calculados dinamicamente com base no número exato de amostras
 * para a volta em questão.
 *
 * @param samples Ponteiro para o array de amostras do sinal de entrada para UMA VOLTA.
 * @param num_samples_this_turn Número exato de amostras contidas NESTA volta.
 * @param freq_this_turn_hz Frequência REAL de rotação (RPM/60) DESTA volta em Hertz (Hz).
 * @param fixed_sampling_rate_hz Taxa de amostragem FIXA do seu ADC em Hertz (Hz).
 * @return GoertzelResult Estrutura contendo as componentes real e imaginária da DFT.
 * Retorna {0.0f, 0.0f} se os parâmetros forem inválidos.
 */
GoertzelResult goertzel_filter_variable_N(const adc_type *samples, int num_samples_this_turn,
                                          float freq_this_turn_hz, float fixed_sampling_rate_hz) {
    GoertzelResult result = {0.0f, 0.0f};

    if (num_samples_this_turn <= 0 || fixed_sampling_rate_hz <= 0 || freq_this_turn_hz <= 0) {
        // Retorna zero se os parâmetros forem inválidos
        return result;
    }

    // Calcula o parâmetro 'k_float' para a frequência alvo (fundamental)
    // Para a frequência fundamental, esperamos que isso seja ~1.0
    float k_float = (float)num_samples_this_turn * freq_this_turn_hz / fixed_sampling_rate_hz;

    // A frequência angular normalizada é calculada com o k_float exato,
    // garantindo que o filtro Goertzel esteja sintonizado na frequência real da volta.
    float omega = (2.0f * M_PI * k_float) / (float)num_samples_this_turn;
    float coeff = 2.0f * cosf(omega);

    float s0 = 0.0f; // y[n]
    float s1 = 0.0f; // y[n-1]
    float s2 = 0.0f; // y[n-2]

    // Executa o filtro Goertzel para todas as amostras desta volta
    for (int i = 0; i < num_samples_this_turn; i++) {
        s0 = (float)samples[i] + coeff * s1 - s2; // É bom converter samples[i] para float aqui
//        s0 = (coeff * (s1 - s2)) + (float)samples[i]; // É bom converter samples[i] para float aqui
        s2 = s1;
        s1 = s0;
    }

    // Calcula as componentes real e imaginária do resultado da DFT
    result.real = s1 - s2 * cosf(omega);
    result.imag = s2 * sinf(omega);

    return result;
}



// --- Função para Calcular Magnitude e Fase do Resultado do Goertzel ---
// Esta função permanece a mesma, pois a interpretação do resultado complexo é universal.
/**
 * @brief Calcula a magnitude de pico e a fase a partir do resultado complexo do Goertzel.
 *
 * @param goertzel_res Resultado complexo obtido da função goertzel_filter_variable_N.
 * @param num_samples_used Número total de amostras usadas no cálculo do Goertzel (N real da volta).
 * @param magnitude Ponteiro para float onde a magnitude de pico será armazenada.
 * @param phase_degrees Ponteiro para float onde a fase em graus (0-360) será armazenada.
 */
void calculate_goertzel_phase_magnitude(GoertzelResult goertzel_res, int num_samples_used,
		adc_type *magnitude, float *phase_degrees) {
    // Magnitude: sqrt(real^2 + imag^2)
    // O resultado do Goertzel é X[k] * 2, então dividimos por N para normalizar,
    // e por 2 novamente para obter a amplitude de pico para um sinal senoidal real.
    // Portanto, a divisão efetiva é por N.
    *magnitude = (adc_type)(sqrtf(goertzel_res.real * goertzel_res.real + goertzel_res.imag * goertzel_res.imag) / (float)num_samples_used);

    // Fase: atan2(imag, real)
    // atan2f retorna a fase em radianos (-PI a PI)
    float phase_rad = atan2f(goertzel_res.imag, goertzel_res.real);

    // Converte para graus (0 a 360) e garante um valor positivo
    *phase_degrees = phase_rad * (180.0f / M_PI);
    if (*phase_degrees < 0.0f) {
        *phase_degrees += 360.0f;
    }
}


adc_type filtro_iirCOD(adc_type inp){
	bal_filter_type v = filtro_iir_ai(inp);
	return (adc_type)v;
}


//http://t-filter.engineerjs.com/


void SetFiltCOD(void){
	Seta_Filtro_AI();
}


void filtiirCOD(adc_type * input, uint32_t length) {
	adc_type *buffer = input;
//	for(int i = 0; i < 10; i++){
//		Filtro.Delays[i] = 0;
//	}
	reseta_filtro();
	int j = length - 1;
	buffer = input;
    while(j){
    	buffer[j] = filtro_iirCOD(buffer[j]);
    	j--;
    }
}

void FindMinMax(adc_type *buffer, uint32_t length, adc_type *min, adc_type *max) {
    if (length == 0) return; // Evita erro em buffer vazio

    adc_type minValue = buffer[0];
    adc_type maxValue = buffer[0];

    for (uint32_t i = 1; i < length; i++) {
        minValue = (buffer[i] < minValue) ? buffer[i] : minValue;
        maxValue = (buffer[i] > maxValue) ? buffer[i] : maxValue;
    }

    *min = minValue;
    *max = maxValue;
}


//float interp_pico(float y1, float y2, float y3) {
//    float denom = (y1 - 2*y2 + y3);
//    if (denom == 0) return 0;  // evita divisão por zero
//    float delta = 0.5f * (y1 - y3) / denom;
//    return delta;  // valor entre -0.5 e +0.5
//}

int FindPosMax(void) {
//    adc_type *buffer = ADCBuffer[Bal.SampleInitPos[SeccaoAnalizada]];
    int posMaxValue = 0;
    int posMinValue = 0;
    int li;
    int lf;
    int pos;
	for(int i = 0; i < Bal.QuantVoltas - 1; i++){
    	li = Balanco.SampleInitPos[Bal.Canal][i];
    	lf = Balanco.SampleInitPos[Bal.Canal][i + 1] - 1;

    	adc_type maxValue = ADCBuffer[li];
    	adc_type minValue = ADCBuffer[li];
    	li++;
    	for (int j = li; j < lf; j++) {
    		if((ADCBuffer[j] > maxValue) && (ADCBuffer[j] > 0)){
    			posMaxValue = j;
    			maxValue = ADCBuffer[j];
    			pos = lf - j;
    		}
    		if(ADCBuffer[j] < minValue){
    			posMinValue = j;
    			minValue = ADCBuffer[j];
    			pos = lf - j;
    		}
    	}
        Balanco.PosMaxAmpli[Bal.Canal][i] = posMaxValue;
        Balanco.PosMinAmpli[Bal.Canal][i] = posMinValue;
        Balanco.MaxAmpli[Bal.Canal][i] = maxValue;
        Balanco.MinAmpli[Bal.Canal][i] = minValue;
    }
	return pos;
}

//void FindPosMax2(int SeccaoAnalizada) {
////    adc_type *buffer = ADCBuffer[Bal.SampleInitPos[SeccaoAnalizada]];
//    adc_type posValue = 0;
//
//    int li = Balanco.SampleInitPos[Bal.Canal][SeccaoAnalizada];
//    int lf = Balanco.SampleInitPos[Bal.Canal][SeccaoAnalizada + 1] - 1;
//    adc_type maxValue = ADCBuffer[li];
//
//    for (uint32_t j = li; j < lf; j++) {
//        if(ADCBuffer[j] >= maxValue){
//        	posValue = j;
//            maxValue = ADCBuffer[j];
//        }
//    }
//
//    Balanco.PosMaxAmpli[Bal.Canal][SeccaoAnalizada] = posValue;
//    Balanco.MaxAmpli[Bal.Canal][SeccaoAnalizada] = maxValue;
//}

//void FindPosMin(int SeccaoAnalizada) {
////    adc_type *buffer = ADCBuffer[Bal.SampleInitPos[SeccaoAnalizada]];
//    adc_type posValue = 0;
//
//    int li = Balanco.SampleInitPos[Bal.Canal][SeccaoAnalizada];
//    int lf = Balanco.SampleInitPos[Bal.Canal][SeccaoAnalizada + 1] - 1;
//    adc_type minValue = ADCBuffer[li];
//
//    for (uint32_t j = li; j < lf; j++) {
//        if(ADCBuffer[j] < minValue){
//        	posValue = j;
//            minValue = ADCBuffer[j];
//        }
//    }
//
//    Balanco.PosMaxAmpli[Bal.Canal][SeccaoAnalizada] = posValue;
//    Balanco.MaxAmpli[Bal.Canal][SeccaoAnalizada] = minValue;
//}
//

//float deg2rad(float graus) {
//    return graus * M_PI / 180.0f;
//}

//float rad2deg(float rad) {
//    float deg = rad * 180.0f / M_PI;
//    while (deg < 0) deg += 360.0f;
//    while (deg >= 360.0f) deg -= 360.0f;
//    return deg;
//}

float diff_angular(float a, float b) {
    float diff = fabsf(a - b);
    return (diff > 180.0f) ? (360.0f - diff) : diff;
}

// Calcula a média angular a partir de uma referência
//float media_angular_adaptativa(const float *dados, int tamanho, float *media_ant, float limite, float alfa) {
//    float soma_sin = 0.0f, soma_cos = 0.0f;
//    int cont_validos = 0;
//
//    for (int i = 1; i < tamanho - 1; i++) {
//        if (diff_angular(dados[i], *media_ant) <= limite) {
//            float rad = deg2rad(dados[i]);
//            soma_sin += sinf(rad);
//            soma_cos += cosf(rad);
//            cont_validos++;
//        }
//    }
//    float nova_media_rad = atan2f(soma_sin, soma_cos);
//    float nova_media_deg = rad2deg(nova_media_rad);
//    // Suavização com média ponderada
//    *media_ant = (1.0f - alfa) * (*media_ant) + alfa * nova_media_deg;
////    printf("Media angular atualizada: %.2f° (baseada em %d valores)\r\n", *media_ant, cont_validos);
//    return *media_ant;
//}

//#include <math.h>

//#define PI 3.14159265358979323846
#define DEG_TO_RAD(angle) ((angle) * PI / 180.0)
#define RAD_TO_DEG(angle) ((angle) * 180.0 / PI)

//float calcular_media_angular_suavizada(float *valores, int n, float media_anterior, float alfa)
//{
//    float soma_sin = 0.0f;
//    float soma_cos = 0.0f;
//    float media_angular, media_angular_filtrada;
//
//    // Calcula soma dos vetores seno e cosseno
//    for(int i = 0; i < n; i++)
//    {
//        float ang_rad = DEG_TO_RAD(valores[i]);
//        soma_sin += sinf(ang_rad);
//        soma_cos += cosf(ang_rad);
//    }
//
//    // Calcula média angular em radianos
//    float media_rad = atan2f(soma_sin, soma_cos);
//    media_angular = RAD_TO_DEG(media_rad);
//
//    // Ajusta para [0, 360)
//    if(media_angular < 0)
//        media_angular += 360.0f;
//
//    // Suaviza com valor anterior (Filtro Exponencial)
//    media_angular_filtrada = alfa * media_angular + (1.0f - alfa) * media_anterior;
//
//    return media_angular_filtrada;
//}

float media_amplitude_estavel(const int16_t *valores, int n, float media_anterior, int limiar_outlier, float fator_suavizacao) {
    int64_t soma = 0;
    int count = 0;

    for (int i = 0; i < n; i++) {
        if (abs(valores[i] - (int)media_anterior) <= limiar_outlier) {
            soma += valores[i];
            count++;
        }
    }

    if (count == 0) {
        // Nenhum valor válido, retorna a média anterior
        return media_anterior;
    }

    float media_nova = (float)soma / count;

    // Suavização exponencial
    float suavizada = (1.0f - fator_suavizacao) * media_anterior + fator_suavizacao * media_nova;
    return suavizada;
}

float media_angular_estavel(const float *valores, int n, float media_anterior, float limiar_outlier, float fator_suavizacao) {
    float soma_sin = 0.0f, soma_cos = 0.0f;
    int count = 0;

    for (int i = 0; i < n; i++) {
        if (diff_angular(valores[i], media_anterior) <= limiar_outlier) {
            soma_sin += sinf(DEG_TO_RAD(valores[i]));
            soma_cos += cosf(DEG_TO_RAD(valores[i]));
            count++;
        }
    }

    if (count == 0) {
        // Nenhum valor passou no filtro, retorna suavização da média anterior
        return media_anterior;
    }

    float nova_media_rad = atan2f(soma_sin, soma_cos);
    float nova_media = fmodf(RAD_TO_DEG(nova_media_rad) + 360.0f, 360.0f);

    // Suavização exponencial com a média anterior
    float suavizada = fmodf((1.0f - fator_suavizacao) * media_anterior + fator_suavizacao * nova_media + 360.0f, 360.0f);
    return suavizada;
}

//void apply_hanning_window(adc_type *signal_data, int num_samples) {
//    for (int n = 0; n < num_samples; n++) {
//        float window_coefficient = 0.5f * (1.0f - cosf(2.0f * M_PI * n / (float)(num_samples - 1)));
//        float v = (float)signal_data[n];
//        v *= window_coefficient;
//        signal_data[n] = (adc_type)v;
//    }
//}

float angle_diff_deg(float a, float b) {
    float diff = fmodf(a - b, 360.0f);  // diferença no intervalo [-360, 360)
    if (diff < 0) {
        diff += 360.0f;                // normaliza para [0, 360)
    }
    if (diff > 180.0f) {
        diff = 360.0f - diff;          // pega o menor ângulo
    }
    return diff;                       // sempre entre 0 e 180
}


void GetPhaseAmpli(int init, int fim){
	adc_type measured_amplitudes;
//	uint32_t media_ampli = 0;
//	apply_hanning_window(ADCBuffer, Bal.GetSamples);
	for(int i = init; i < fim; i++){
//	for(int i = 1; i < Bal.QuantVoltas; i++){
		int quant_amostras = Balanco.SampleInitPos[Bal.Canal][i + 1] - Balanco.SampleInitPos[Bal.Canal][i];

//		GoertzelResult goertzel_res = goertzel_filter_variable_N(
		GoertzelResult goertzel_res = sinefit_filter_variable_N (
//		GoertzelResult goertzel_res = apfft_single_bin_variable_N(
											&ADCBuffer[Balanco.SampleInitPos[Bal.Canal][i]],
											quant_amostras,
											Bal.RPM.RPMFreq,
											Bal.FreqSample);

	        // --- Calcular Magnitude e Fase ---
		calculate_goertzel_phase_magnitude(goertzel_res, quant_amostras,
	                                           &measured_amplitudes, &Balanco.Fases[Bal.Canal][i]);
//		calculate_goertzel_phase_magnitude(goertzel_res, quant_amostras,
//	                                           &Balanco.MaxAmpli[Bal.Canal][i], &Balanco.Fases[Bal.Canal][i]);
	}

	if(angle_diff_deg(Bal.FaseMediaAnterior[Bal.Canal], Balanco.Fases[Bal.Canal][4]) > 50.0){
		Bal.FaseMediaAnterior[Bal.Canal] = Balanco.Fases[Bal.Canal][4];
	}



//	if(Bal.FaseMediaAnterior[Bal.Canal] == 0.0f){
//		Bal.FaseMediaAnterior[Bal.Canal] = Balanco.Fases[Bal.Canal][4];
//	}

	Bal.FaseMediaAnterior[Bal.Canal] = media_angular_estavel(&Balanco.Fases[Bal.Canal][init], fim - init, (float)Bal.FaseMediaAnterior[Bal.Canal], 20.0, 0.3);

	Bal.FaseValida[Bal.Canal] = add_and_get_angular_moving_average(&ama_state[Bal.Canal], Bal.FaseMediaAnterior[Bal.Canal] );

//	Bal.FaseMediaAnterior[Bal.Canal] = Bal.FaseValida[Bal.Canal];

//	GetAmpli(init, fim);
}

void GetPhaseAmpli2(int init, int fim){
	adc_type measured_amplitudes;
//	apply_hanning_window(ADCBuffer, Bal.GetSamples);
	for(int i = init; i < fim; i++){
		int quant_amostras = Balanco.SampleInitPos[Bal.Canal][i + 1] - Balanco.SampleInitPos[Bal.Canal][i];

		GoertzelResult goertzel_res = goertzel_filter_variable_N(
											&ADCBuffer[Balanco.SampleInitPos[Bal.Canal][i]],
											quant_amostras,
											Bal.RPM.RPMFreq,
											Bal.FreqSample);

	        // --- Calcular Magnitude e Fase ---
		calculate_goertzel_phase_magnitude(goertzel_res, quant_amostras,
	                                           &measured_amplitudes, &Balanco.Fases[Bal.Canal][i]);
	}
	if(angle_diff_deg(Bal.FaseMediaAnterior[Bal.Canal], Balanco.Fases[Bal.Canal][4]) > 50.0){
		Bal.FaseMediaAnterior[Bal.Canal] = Balanco.Fases[Bal.Canal][4];
	}

//	Bal.FaseValida[Bal.Canal] = media_angular_estavel(&Balanco.Fases[Bal.Canal][init], fim - init, (float)Bal.FaseMediaAnterior[Bal.Canal], 20.0, 0.3);
//	Bal.FaseMediaAnterior[Bal.Canal] = Bal.FaseValida[Bal.Canal];


	Bal.FaseMediaAnterior[Bal.Canal] = media_angular_estavel(&Balanco.Fases[Bal.Canal][init], fim - init, (float)Bal.FaseMediaAnterior[Bal.Canal], 20.0, 0.3);
//	Bal.FaseMediaAnterior[Bal.Canal] = Bal.FaseValida[Bal.Canal];

	Bal.FaseValida[Bal.Canal] = add_and_get_angular_moving_average(&ama_state[Bal.Canal], Bal.FaseMediaAnterior[Bal.Canal] );

}




//Bal.AmpliMediaAnterior[Bal.Canal] = Bal.AmpliValido[Bal.Canal]
void GetAmpli(int init, int fim){

	uint32_t media_ampli = 0;
	int d = 0;
	for (int i = init; i < fim; i++) {
		media_ampli += Balanco.MaxAmpli[Bal.Canal][i];
		d++;
	}
	media_ampli /= d;
	if(abs(Bal.AmpliMediaAnterior[Bal.Canal] - (int)media_ampli) > 20){
		Bal.AmpliMediaAnterior[Bal.Canal] = media_ampli;
	}

	Bal.AmpliMediaAnterior[Bal.Canal] = (adc_type)media_amplitude_estavel(&Balanco.MaxAmpli[Bal.Canal][init], fim - init, Bal.AmpliMediaAnterior[Bal.Canal], Bal.OutlierAnterior[Bal.Canal], 0.3f);
	Bal.OutlierAnterior[Bal.Canal] = (adc_type) (Bal.AmpliMediaAnterior[Bal.Canal] * 1.2);
//	Bal.AmpliMediaAnterior[Bal.Canal] = Bal.AmpliValido[Bal.Canal];

	Bal.AmpliValido[Bal.Canal] = add_and_get_int_moving_average(&ama_state[Bal.Canal], Bal.AmpliMediaAnterior[Bal.Canal]);
}

//Bal.AmpliMediaAnterior[Bal.Canal] = Bal.AmpliValido[Bal.Canal]
void GetAmpliCarga(int init, int fim){

	uint32_t media_ampli = 0;
	int d = 0;
	for (int i = init; i < fim; i++) {
		media_ampli += Balanco.MaxAmpli[Bal.Canal][i];
		d++;
	}
	media_ampli /= d;
	if(abs(Bal.AmpliMediaAnterior[Bal.Canal] - (int)media_ampli) > 200){
		Bal.AmpliMediaAnterior[Bal.Canal] = media_ampli;
	}

	Bal.AmpliMediaAnterior[Bal.Canal] = (adc_type)media_amplitude_estavel(&Balanco.MaxAmpli[Bal.Canal][init], fim - init, Bal.AmpliMediaAnterior[Bal.Canal], Bal.OutlierAnterior[Bal.Canal], 0.3f);
	Bal.OutlierAnterior[Bal.Canal] = (adc_type) (Bal.AmpliMediaAnterior[Bal.Canal] * 1.2);
//	Bal.AmpliMediaAnterior[Bal.Canal] = Bal.AmpliValido[Bal.Canal];

	media_ampli = add_and_get_int_moving_average(&ama_state[Bal.Canal], Bal.AmpliMediaAnterior[Bal.Canal]);

	Bal.AmpliValido[Bal.Canal] = (((((double)media_ampli * VCONST) * Bal.CapAtivo[Bal.Canal]) * 1E12) / pC_N) * 1000.0f;
}



//void GetPhaseAmpliHampel(void){
//	adc_type measured_amplitudes;
////	uint32_t media_ampli = 0;
////	for(int i = init; i < fim; i++){
//	for(int i = 1; i < Bal.QuantVoltas; i++){
//		int quant_amostras = Balanco.SampleInitPos[Bal.Canal][i + 1] - Balanco.SampleInitPos[Bal.Canal][i];
//
//		GoertzelResult goertzel_res = goertzel_filter_variable_N(
//											&ADCBuffer[Balanco.SampleInitPos[Bal.Canal][i]],
//											quant_amostras,
//											Bal.RPM.RPMFreq,
//											Bal.FreqSample);
//
//	        // --- Calcular Magnitude e Fase ---
//		calculate_goertzel_phase_magnitude(goertzel_res, quant_amostras,
//	                                           &measured_amplitudes, &Balanco.Fases[Bal.Canal][i]);
//		bal_hampel_update_fase(Bal.Canal, Balanco.Fases[Bal.Canal][i]);
//	}
//}

//void GetAmpliHampel(void){
//	for (int i = 0; i < Bal.QuantVoltas; i++) {
//		bal_hampel_update_ampli(Bal.Canal, Balanco.MaxAmpli[Bal.Canal][i]);
//	}
//}



//void GetPhases2(int SeccaoAnalizada){
//	float delta_pos = (float)(Balanco.PosMaxAmpli[Bal.Canal][SeccaoAnalizada] - Balanco.SampleInitPos[Bal.Canal][SeccaoAnalizada]);
//
//	float delta_phase = (float)(delta_pos / (Balanco.PosMaxAmpli[Bal.Canal][SeccaoAnalizada + 1] - Balanco.PosMaxAmpli[Bal.Canal][SeccaoAnalizada])) * 360.0f;
//    if (delta_phase < 0){
//		delta_phase += 360.0f;
//	}else
//	if(delta_phase >= 360.0f){
//	    delta_phase -= 360.0f;
//	}
//    Balanco.Fases[Bal.Canal][SeccaoAnalizada] = fmod(delta_phase, 360.0f);
//}

//void IFX_PeakingFilter_Init(IFX_PeakingFilter *filt, float sampleRate_Hz){
//
//	 filt->sampleTime_s = 1.0f /sampleRate_Hz;
//
//	 for (int n = 0; n < 3; n++){
//		 filt->x[n] = 0.0f;
//		 filt->y[n] = 0.0f;
//	 }
//	 IFX_PeakingFilter_SetPamameters(filt, 1.0f, 0.0f, 1.0f);
//}
//
//
//void IFX_PeakingFilter_SetPamameters(IFX_PeakingFilter *filt, float centerFrequency_Hz, float bandwidth_Hz, float boostCut_linear){
//	 //converte hz em rad  pre-warp
//	 float wcT = 2.0f * tanf(M_PI * centerFrequency_Hz * filt->sampleTime_s);
//
//
//	 float Q = bandwidth_Hz / centerFrequency_Hz;
//
//	 filt->a[0] = 4.0f + 2.0f * (boostCut_linear / Q) * wcT + wcT * wcT;
//	 filt->a[1] = 2.0f * wcT + wcT -8.0f;
//	 filt->a[2] = 4.0f - 2.0f * (boostCut_linear / Q) * wcT + wcT * wcT;
//
//	 filt->b[0] = 1.0f /(4.0f + 2.0f /Q * wcT + wcT * wcT);
//	 filt->b[1] = -(2.0f  * wcT * wcT - 8.0f);
//	 filt->b[2] = -(4.0f - 2.0f /Q * wcT + wcT * wcT);
//
//}
//
//
//float IFX_PeakingFilter_Update(IFX_PeakingFilter *filt, float in){
//	 filt->x[2] = filt->x[1];
//	 filt->x[1] = filt->x[0];
//	 filt->x[0] = in;
//
//	 filt->y[2] = filt->y[1];
//	 filt->y[1] = filt->y[0];
//
//	 filt->y[0] = (filt->a[0] * filt->x[0] + filt->a[1] * filt->x[1] + filt->a[2] * filt->x[2]
//				+ (filt->b[1] * filt->y[1] + filt->b[2] * filt->y[2])) * filt->b[0];
//	 return (filt->y[0]);
//}
//
//void RunPeakFiltro(adc_type *inp, adc_type *out, int q){
//	float dinp, dout;
//
////	memset(out, 0, ADC_BUFFER_PNT - 1);
//	for (int i = 0; i < q; i++){
//		dinp = UINT16_TO_FLOAT * *inp++;
//		dout = IFX_PeakingFilter_Update(&filt, dinp);
//		*out++ = (short) (FLOAT_TO_UINT16 * dout);
//
////		*out++ = (uint16_t)IFX_PeakingFilter_Update(&filt, (float) *inp++);
//
//	}
//
//}
//
//
//
//
//
//


