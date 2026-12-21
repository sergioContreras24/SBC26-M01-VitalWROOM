#ifndef IAQ_CORE_H
#define IAQ_CORE_H

#include <stdint.h>
#include "esp_err.h"

#define AIR_QUALITY_MINIMUM_CARBON_DIOXIDE_PARTS_PER_MILLION 450.0f
#define AIR_QUALITY_MAXIMUM_CARBON_DIOXIDE_PARTS_PER_MILLION 2000.0f

#define AIR_QUALITY_MINIMUM_ORGANIC_COMPOUNDS_PARTS_PER_BILLION 125.0f
#define AIR_QUALITY_MAXIMUM_ORGANIC_COMPOUNDS_PARTS_PER_BILLION 600.0f

typedef struct {
    uint16_t carbon_dioxide_parts_per_million;
    float carbon_dioxide_percentage;
    uint16_t volatile_organic_compounds_parts_per_billion;
    float volatile_organic_compounds_percentage;
    uint8_t sensor_status;
} air_quality_data_t;

float carbon_dioxide_reading_to_percentage(uint16_t carbon_dioxide_reading_parts_per_million);
float organic_compound_reading_to_percentage(uint16_t volatile_organic_compound_reading_parts_per_billion);
esp_err_t air_quality_read_data(air_quality_data_t *data);

#endif
