/*
 * arquivos.c
 *
 *  Created on: Nov 18, 2024
 *      Author: fmaes
 */

//*********************************************************************************
//#include "fatfs.h"
#include "main.h"
#include "string.h"
#include "rhemabal.h"
#include "arquivos.h"
#include "fatfs.h"
#include "diskio.h"
#include "memW25.h"
#include "cJSON.h"
#include "utils.h"

//#include "W25Q.h"
#include <stdio.h>
#include <ctype.h>
#include <string.h>

extern uint32_t TotalSize, FreeSpace;
extern FIL fil;
extern FATFS FatFs;
extern TBal Bal;
extern TAmpliCanal AmpliCanal[2];
extern TFiltro Filtro;

DWORD fre_clust, fre_sect, tot_sect;

extern uint8_t ReadFlashBuf[SPIF_SECTOR_SIZE];
//extern uint8_t WriteFlashBuf[SPIF_SECTOR_SIZE];

// Buffer temporário
uint8_t Buffer[4096];

int8_t InitCard(void){
	FATFS *fs;
	FRESULT FR_Status;
//	BYTE work[4096];
//	DWORD fre_sect, tot_sect;

	FR_Status = f_mount(&FatFs, "", 1);
	if (FR_Status != FR_OK){
//		f_mkfs("", FM_FAT32, 0, work, sizeof(work));
	}else{
		/* Get volume information and free clusters of drive 1 */
		FR_Status = f_getfree("0:", &fre_clust, &fs);
//		if (FR_Status) die(FR_Status);

		/* Get total sectors and free sectors */
		tot_sect = (fs->n_fatent - 2) * fs->csize;
		fre_sect = fre_clust * fs->csize;
	}
	return (int8_t)FR_Status;
}

void LeMem(uint32_t setor){
	SPIF_ReadSector(pW25Q, setor, ReadFlashBuf, 4096, 0);
}

void GravaMem(uint32_t setor){
	short d = 0;
	short *v = (short *)&ReadFlashBuf;
	for(int i = 0; i < 2048; i++){
		*v++ = d++;
	}
	SPIF_WriteSector(pW25Q, setor, ReadFlashBuf, SPIF_SECTOR_SIZE, 0);
}


uint8_t GetJSon(void){
	cJSON *Config;
	cJSON *Itens;

	Config = cJSON_Parse((char *)Buffer);
	Itens = cJSON_GetObjectItemCaseSensitive(Config, "sens_C1");
	if(Itens == NULL){
		return 1;
	}
	AmpliCanal[CANAL1].InputGain = cJSON_GetNumberValue(Itens);

	Itens = cJSON_GetObjectItemCaseSensitive(Config, "ampli_C1");
	if(Itens == NULL){
		return 1;
	}
	AmpliCanal[CANAL1].PotGain = cJSON_GetNumberValue(Itens);

	Itens = cJSON_GetObjectItemCaseSensitive(Config, "gain_C1");
	if(Itens == NULL){
		return 1;
	}
	AmpliCanal[CANAL1].PGAGain = cJSON_GetNumberValue(Itens);

	Itens = cJSON_GetObjectItemCaseSensitive(Config, "sens_C2");
	if(Itens == NULL){
		return 1;
	}
	AmpliCanal[CANAL2].InputGain = cJSON_GetNumberValue(Itens);

	Itens = cJSON_GetObjectItemCaseSensitive(Config, "ampli_C2");
	if(Itens == NULL){
		return 1;
	}
	AmpliCanal[CANAL2].PotGain = cJSON_GetNumberValue(Itens);

	Itens = cJSON_GetObjectItemCaseSensitive(Config, "gain_C2");
	if(Itens == NULL){
		return 1;
	}
	AmpliCanal[CANAL2].PGAGain = cJSON_GetNumberValue(Itens);


	Itens = cJSON_GetObjectItemCaseSensitive(Config, "canal1_dir");
	if(Itens == NULL){
		return 1;
	}
	AmpliCanal[CANAL1].CanalDir = cJSON_GetNumberValue(Itens);


	Itens = cJSON_GetObjectItemCaseSensitive(Config, "canal2_dir");
	if(Itens == NULL){
		return 1;
	}
	AmpliCanal[CANAL2].CanalDir = cJSON_GetNumberValue(Itens);


	Itens = cJSON_GetObjectItemCaseSensitive(Config, "filtro_q1");
	if(Itens == NULL){
		return 1;
	}
	Filtro.Q = (float)cJSON_GetNumberValue(Itens);

	Itens = cJSON_GetObjectItemCaseSensitive(Config, "quant_por_grau");
	if(Itens == NULL){
		return 1;
	}
	Bal.QuantPorGrau = (float)cJSON_GetNumberValue(Itens);

	Itens = cJSON_GetObjectItemCaseSensitive(Config, "quant_voltas");
	if(Itens == NULL){
		return 1;
	}
	Bal.QuantVoltas = (float)cJSON_GetNumberValue(Itens);


	Itens = cJSON_GetObjectItemCaseSensitive(Config, "quant_media1");
	if(Itens == NULL){
		return 1;
	}
	Bal.QuantMedia[0] = cJSON_GetNumberValue(Itens);

	Itens = cJSON_GetObjectItemCaseSensitive(Config, "quant_media2");
	if(Itens == NULL){
		return 1;
	}
	Bal.QuantMedia[1] = cJSON_GetNumberValue(Itens);



	cJSON_Delete(Config);

//	Bal.RPM.RPMReferencia = 600.0f;
//	Bal.QuantPorGrau = 5;
//	Bal.QuantVoltas = 8;
//	Bal.FreqSample = (uint32_t)(Bal.RPM.RPMReferencia / 60) * (Bal.QuantPorGrau * 360);
	Bal.FiltroOn = 0;

	return 0;
}

uint8_t SetJSon(void){
	cJSON *config;

	config = cJSON_CreateObject();
	cJSON_AddNumberToObject(config, "sens_C1", AmpliCanal[CANAL1].InputGain);
	cJSON_AddNumberToObject(config, "ampli_C1", AmpliCanal[CANAL1].PotGain);
	cJSON_AddNumberToObject(config, "gain_C1", AmpliCanal[CANAL1].PGAGain);
	cJSON_AddNumberToObject(config, "sens_C2", AmpliCanal[CANAL2].InputGain);
	cJSON_AddNumberToObject(config, "ampli_C2", AmpliCanal[CANAL2].PotGain);
	cJSON_AddNumberToObject(config, "gain_C2", AmpliCanal[CANAL2].PGAGain);
	cJSON_AddNumberToObject(config, "canal1_dir", AmpliCanal[CANAL1].CanalDir);
	cJSON_AddNumberToObject(config, "canal2_dir", AmpliCanal[CANAL2].CanalDir);
	cJSON_AddNumberToObject(config, "filtro_q1", Filtro.Q);
	cJSON_AddNumberToObject(config, "quant_por_grau", Bal.QuantPorGrau);
	cJSON_AddNumberToObject(config, "quant_voltas", Bal.QuantVoltas);
	cJSON_AddNumberToObject(config, "quant_media1", Bal.QuantMedia[0]);
	cJSON_AddNumberToObject(config, "quant_media2", Bal.QuantMedia[1]);

	char *pt;
	pt = (char *)&Buffer;
	pt = cJSON_Print(config);
	cJSON_Delete(config);
	return 0;
}


void GetConfig(void){
	ReadFile("/config.txt.txt", Buffer);
	if(GetJSon()){
		SetFabrica();
		SetConfig();
	}
}

void SetConfig(void){
	if(!SetJSon()){
		WriteFile("config.txt", (char *)Buffer);
	}
}

void SetFabrica(void){
	AmpliCanal[CANAL1].InputGain = 2;
	AmpliCanal[CANAL1].PGAGain = 1;
	AmpliCanal[CANAL1].PotGain = PercentToValue(70);
	AmpliCanal[CANAL2].InputGain = 2;
	AmpliCanal[CANAL2].PGAGain = 1;
	AmpliCanal[CANAL2].PotGain = PercentToValue(70);
	AmpliCanal[CANAL1].CanalDir = 0;
	AmpliCanal[CANAL2].CanalDir = 0;
	Bal.RPM.RPMReferencia = 600.0f;
	Bal.QuantPorGrau = 5;
	Bal.QuantVoltas = 8;
	Bal.QuantMedia[0] = 10;
	Bal.QuantMedia[1] = 10;
	Bal.FreqSample = (uint32_t)(Bal.RPM.RPMReferencia / 60) * (Bal.QuantPorGrau * 360);
	Bal.FiltroOn = 0;
//	Bal.FreqSample = (uint32_t)((Bal.RPM.RPMReferencia / 60) * (Bal.QuantPorVoltas * 360)) - (Bal.QuantPorVoltas * Bal.QuantVoltas) ;
//	memset((uint8_t *)Balanco.SampleInitPos, 0, sizeof(Bal.SampleInitPos));
//	memset((uint8_t *)Balanco.SampleRPMPos, 0, sizeof(Bal.SampleRPMPos));
}

//*********************************************************************************
//
//*********************************************************************************
uint32_t LenFile(char *path){
  uint32_t t = 0;
  return t;
}

//*********************************************************************************
//
//*********************************************************************************
uint8_t listDir(void){
	uint8_t e = 1, l = 1;
    DIR dir;         // Diretório
    FILINFO fileInfo; // Informações sobre o arquivo
    FRESULT res;

    // Abre o diretório raiz
    res = f_opendir(&dir, (TCHAR *) "");
    if (res == FR_OK) {
        while (1) {
            // Lê o próximo item no diretório
            res = f_readdir(&dir, &fileInfo);
            if (res != FR_OK || fileInfo.fname[0] == '\0')
            	break; // Fim do diretório
            if (!(fileInfo.fattrib & AM_DIR)) {
                // É um arquivo, imprime o nome e tamanho
//            	printf("Nome: %s, Tamanho: %ln bytes\n", fileInfo.fname);
            	printf("% 2d - Nome: %s, Tamanho: %lu bytes\r\n", l++, fileInfo.fname, (unsigned long )fileInfo.fsize);
            } else {
                // É um diretório, imprime o nome
            	printf("% 2d - [DIRETORIO] %s\r\n", l++, fileInfo.fname);
            }
        }
        f_closedir(&dir); // Fecha o diretório
    } else {
    	printf("Erro ao abrir o diretório: %d\r\n", res);
    }
	printf("\r\n% 2d - Fim\r\n", l);
	return e;
}


//*************************************************************
//AR/Config.txt
//*************************************************************
uint8_t ReadFile(char *path, uint8_t *dest){
	uint8_t e = 1;
	FILINFO finfo;
	FRESULT fres;
//	uint8_t filbuf[200];

	fres = f_open(&fil, (const TCHAR *)path, FA_READ);
	if (fres != FR_OK) {
		printf((char *)"f_open error\r\n");
	}else{
		fres = f_stat((const TCHAR *)path, &finfo);
		f_gets((TCHAR *)dest, finfo.fsize , &fil);
		f_close(&fil);
	}
	e = 0;
	return e;
}

//*************************************************************
//
//*************************************************************
uint8_t WriteFile(char *path, char *message){
	uint8_t e = -1;
	UINT bytes_written, bw;
	FRESULT fres;
	fres = f_open(&fil, path, FA_WRITE | FA_OPEN_ALWAYS | FA_CREATE_ALWAYS);
	if (fres == FR_OK) {
		// Escreve os dados no arquivo
		bw = strlen(message);
		fres = f_write(&fil, message, bw, &bytes_written);
		if (fres == FR_OK && bytes_written == strlen(message)) {
			e = 0;
			printf("Dados escritos com sucesso: \n");
		} else {
			printf("Erro ao escrever no arquivo: %d\n", fres);
		}
		f_close(&fil);  // Fecha o arquivo
	} else {
		printf("Open file error \n");
	}
	return e;
}

