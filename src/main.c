#include "stm32f1xx_hal.h"
#include <stdio.h>
#include <string.h>

TIM_HandleTypeDef htim2;
UART_HandleTypeDef huart1;

void SysTick_Handler(void)
{
    HAL_IncTick();
}

static void GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    /* PC13: Onboard Status LED */
    GPIO_InitStruct.Pin = GPIO_PIN_13;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    /* PA1: HC-SR04 TRIG */
    GPIO_InitStruct.Pin = GPIO_PIN_1;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* PA2: HC-SR04 ECHO */
    GPIO_InitStruct.Pin = GPIO_PIN_2;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* PB0: Green LED, PB1: Yellow LED, PB10: Red LED, PB11: Buzzer */
    GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_10 | GPIO_PIN_11;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* PB12: Reverse Gear Switch (Active LOW with internal Pull-Up) */
    GPIO_InitStruct.Pin = GPIO_PIN_12;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_10 | GPIO_PIN_11, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
}

static void TIM2_Init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();
    htim2.Instance = TIM2;
    htim2.Init.Prescaler = 7; /* 8 MHz / 8 = 1 MHz (1 us tick) */
    htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim2.Init.Period = 0xFFFF;
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    HAL_TIM_Base_Init(&htim2);
    HAL_TIM_Base_Start(&htim2);
}

static void UART1_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitStruct.Pin = GPIO_PIN_9;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_10;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    huart1.Instance = USART1;
    huart1.Init.BaudRate = 115200;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;
    huart1.Init.Mode = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    HAL_UART_Init(&huart1);
}

static void delay_us(uint16_t us)
{
    __HAL_TIM_SET_COUNTER(&htim2, 0);
    while (__HAL_TIM_GET_COUNTER(&htim2) < us)
        ;
}

static uint32_t HCSR04_ReadDistanceCm(void)
{
    uint32_t timeout = 30000;

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_PIN_SET);
    delay_us(10);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1, GPIO_PIN_RESET);

    __HAL_TIM_SET_COUNTER(&htim2, 0);
    while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2) == GPIO_PIN_RESET)
    {
        if (__HAL_TIM_GET_COUNTER(&htim2) > timeout)
            return 0;
    }

    __HAL_TIM_SET_COUNTER(&htim2, 0);
    while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2) == GPIO_PIN_SET)
    {
        if (__HAL_TIM_GET_COUNTER(&htim2) > timeout)
            return 0;
    }

    return (uint32_t)((__HAL_TIM_GET_COUNTER(&htim2) * 0.0343f) / 2.0f);
}

static void UART_Print(const char *msg)
{
    HAL_UART_Transmit(&huart1, (uint8_t *)msg, strlen(msg), 100);
}

static void Set_LEDs(GPIO_PinState g, GPIO_PinState y, GPIO_PinState r)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, g);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, y);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, r);
}

int main(void)
{
    HAL_Init();
    GPIO_Init();
    TIM2_Init();
    UART1_Init();

    char buffer[80];
    uint32_t last_sensor_ms = 0;
    uint32_t last_buzzer_ms = 0;
    uint8_t buzzer_state = 0;
    uint32_t buzzer_interval = 0;
    uint32_t distance = 0;

    char current_gear = 'P'; /* Start in Park */
    uint8_t rx_byte = 0;

    while (1)
    {
        uint32_t now = HAL_GetTick();

        /* Check for incoming gear-shift command from dashboard (P, R, N, D) */
        if (HAL_UART_Receive(&huart1, &rx_byte, 1, 1) == HAL_OK)
        {
            if (rx_byte == 'P' || rx_byte == 'R' || rx_byte == 'N' || rx_byte == 'D')
            {
                current_gear = (char)rx_byte;
            }
        }

        /* Reverse is active if either the dashboard selects 'R' OR the PB12 switch is flipped */
        uint8_t reverse_engaged = (current_gear == 'R') || (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_12) == GPIO_PIN_RESET);

        if (!reverse_engaged)
        {
            Set_LEDs(GPIO_PIN_RESET, GPIO_PIN_RESET, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_11, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
            buzzer_state = 0;

            if (now - last_sensor_ms >= 500)
            {
                last_sensor_ms = now;
                snprintf(buffer, sizeof(buffer),
                         "{\"gear\":\"%c\",\"dist\":0,\"status\":\"STANDBY\"}\r\n",
                         current_gear);
                UART_Print(buffer);
            }
            continue;
        }

        /* Reverse Gear is ENGAGED */
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);

        if (now - last_sensor_ms >= 250)
        {
            last_sensor_ms = now;
            distance = HCSR04_ReadDistanceCm();
            const char *status = "SAFE";

            if (distance == 0 || distance > 150)
            {
                status = "SAFE";
                Set_LEDs(GPIO_PIN_SET, GPIO_PIN_RESET, GPIO_PIN_RESET);
                buzzer_interval = 0; /* Off */
            }
            else if (distance > 80)
            {
                status = "CAUTION";
                Set_LEDs(GPIO_PIN_RESET, GPIO_PIN_SET, GPIO_PIN_RESET);
                buzzer_interval = 600; /* Slow beep */
            }
            else if (distance > 30)
            {
                status = "WARNING";
                Set_LEDs(GPIO_PIN_RESET, GPIO_PIN_SET, GPIO_PIN_RESET);
                buzzer_interval = 250; /* Fast beep */
            }
            else
            {
                status = "DANGER - STOP";
                Set_LEDs(GPIO_PIN_RESET, GPIO_PIN_RESET, GPIO_PIN_SET);
                buzzer_interval = 1; /* Continuous tone */
            }

            snprintf(buffer, sizeof(buffer),
                     "{\"gear\":\"R\",\"dist\":%lu,\"status\":\"%s\"}\r\n",
                     distance, status);
            UART_Print(buffer);
        }

        /* Non-blocking buzzer control */
        if (buzzer_interval == 0)
        {
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_11, GPIO_PIN_RESET);
            buzzer_state = 0;
        }
        else if (buzzer_interval == 1)
        {
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_11, GPIO_PIN_SET);
        }
        else if (now - last_buzzer_ms >= buzzer_interval)
        {
            last_buzzer_ms = now;
            buzzer_state = !buzzer_state;
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_11, buzzer_state ? GPIO_PIN_SET : GPIO_PIN_RESET);
        }
    }
}