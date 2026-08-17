/* SPDX-License-Identifier: BSD-2-Clause */

/*
 *  COPYRIGHT (c) 2026 Abdullah Wasiq (aftwasiq@gmail.com)
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <rtems.h>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <time.h>
#include <errno.h>

#define SCRUTINY_CWRAPPER_EXTRACT_CPP_CONSTANTS 1
#include "scrutiny_cwrapper.h"

/* forward declarations for wrappers */
static void usart_configure( void );
static ssize_t usart_read( uint8_t *in_buffer, size_t size );
static ssize_t usart_write( uint8_t *out_buffer, uint16_t data );

/* forward declarations for tasks */
rtems_task task_100hz( rtems_task_argument ignored );
rtems_task task_idle( rtems_task_argument ignored );
rtems_task Init( rtems_task_argument ignored );

rtems_id    task_id[ 3 ];
rtems_name  task_name[ 3 ];

uint8_t main_handler_buffer[ CPP_CONST_SCRUTINY_C_MAIN_HANDLER_SIZE ];
uint8_t config_buffer[ CPP_CONST_SCRUTINY_C_CONFIG_SIZE ];

uint8_t ff_buffer[ CPP_CONST_SCRUTINY_C_LOOP_HANDLER_FF_SIZE ];
uint8_t vf_buffer[ CPP_CONST_SCRUTINY_C_LOOP_HANDLER_VF_SIZE ];

uint8_t scrutiny_rx_buffer[ 128 ];
uint8_t scrutiny_tx_buffer[ 128 ];
uint8_t scrutiny_datalogging_buffer[ 2048 ];

static int32_t USART2 = -1;

static scrutiny_c_main_handler_t *scrutiny_handler = NULL;
static scrutiny_c_loop_handler_ff_t *task_100hz_lh = NULL;
static scrutiny_c_loop_handler_vf_t *task_idle_lh = NULL;
static scrutiny_c_loop_handler_t *loops[ 2 ];

struct timespec ts;

/* dummy variable for embedded graph */
volatile uint32_t counter = 0;

static void usart_configure( void )
{
  /*
   * This example is specific to the STM32F4 BSP
   *
   * if you are using another BSP, you will need to change the
   * specified UART stream you are passing to open() to whichever
   * your specific BSP uses
   *
   * ensure you are using a free secondary UART stream, and you 
   * enable raw mode (as we do so below)
   */
  USART2 = open( "/dev/ttyS1" , O_RDWR | O_NOCTTY );
  assert( USART2 >= 0 );

  struct termios t;
  
  tcgetattr( USART2, &t );

  /* entering raw mode on a free UART stream (USART2 in our code) */
  /* this will ensure scrutiny sends & receives bytes seamlessly */
  t.c_iflag &= ~( IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON );
  t.c_lflag &= ~( ECHO | ECHONL | ICANON | ISIG | IEXTEN );
  t.c_cflag |= CS8 | CREAD | CLOCAL;  
  t.c_oflag &= ~( OPOST );
  t.c_cc[VMIN] = 0; 
  t.c_cc[VTIME] = 0;
  
  cfsetispeed( &t, B115200 );
  cfsetospeed( &t, B115200 );

  tcsetattr( USART2, TCSANOW, &t );
}

static ssize_t usart_read( uint8_t *in_buffer, size_t size ) 
{ 
  ssize_t bytes = read( USART2, in_buffer, size );
  return bytes;
}

static ssize_t usart_write( uint8_t *out_buffer, uint16_t sent )
{
  ssize_t bytes = write( USART2, out_buffer, sent );
  return bytes;
}

rtems_task task_idle( rtems_task_argument ignored )
{
  while ( true ) {
    static uint32_t last_timestamp = 0U;

    uint8_t in_buffer[ 128 ];
    uint8_t out_buffer[ 128 ];
 
    clock_gettime( CLOCK_MONOTONIC, &ts );
    uint32_t timestamp = ( ts.tv_sec * 1000000 ) + ( ts.tv_nsec / 1000 );
    uint32_t time_delta = timestamp - last_timestamp;

    /* replace the following line if you are using a different transport */
    ssize_t bytes = usart_read( in_buffer, sizeof(in_buffer) ); 

    if ( bytes > 0 ) {
      scrutiny_c_main_handler_receive_data( scrutiny_handler, in_buffer, (uint16_t)bytes );
    }

    scrutiny_c_main_handler_process( scrutiny_handler, time_delta * 10U );
    scrutiny_c_loop_handler_variable_freq_process( task_idle_lh, time_delta * 10U );

    uint16_t to_send = scrutiny_c_main_handler_data_to_send( scrutiny_handler );

    if ( to_send > 0 ) {
      uint16_t sent = scrutiny_c_main_handler_pop_data( scrutiny_handler, out_buffer, sizeof(out_buffer) );

      /* replace the following line if you are using a different transport */
      usart_write( out_buffer, sent );
    }

    last_timestamp = timestamp;

    rtems_task_wake_after( RTEMS_YIELD_PROCESSOR );
  }
}

rtems_task task_100hz( rtems_task_argument ignored ) 
{
  while( true ) {
    counter++; /* example: increment a variable every 100hz */
    scrutiny_c_loop_handler_fixed_freq_process( task_100hz_lh, 10000000U );

    rtems_task_wake_after( RTEMS_MILLISECONDS_TO_TICKS(10) );
  }
}

rtems_task Init( rtems_task_argument ignored )
{
  (void) ignored;

  /* if you are using a different transport, remove this and add your configuration */
  usart_configure();

  /* scrutiny init */
  scrutiny_c_config_t *config = scrutiny_c_config_construct( config_buffer, sizeof(config_buffer) );
  assert( config != NULL );

  scrutiny_c_config_set_buffers(config, 
    scrutiny_rx_buffer, sizeof( scrutiny_rx_buffer ), 
    scrutiny_tx_buffer, sizeof( scrutiny_tx_buffer )
  );

  scrutiny_handler = scrutiny_c_main_handler_construct( main_handler_buffer, sizeof(main_handler_buffer) );

  task_100hz_lh = scrutiny_c_loop_handler_fixed_freq_construct( ff_buffer, sizeof(ff_buffer), 100000, "task_100hz_lh" );
  task_idle_lh = scrutiny_c_loop_handler_variable_freq_construct( vf_buffer, sizeof(vf_buffer), "task_idle_lh" );
  
  loops[ 0 ] = (scrutiny_c_loop_handler_t *)task_100hz_lh;
  loops[ 1 ] = (scrutiny_c_loop_handler_t *)task_idle_lh;

  scrutiny_c_config_set_datalogging_buffers( config, scrutiny_datalogging_buffer, sizeof(scrutiny_datalogging_buffer) );
  scrutiny_c_config_set_loops( config, loops, sizeof(loops) / sizeof(loops[0]) );

  scrutiny_c_main_handler_init( scrutiny_handler, config );

  rtems_status_code status;
  rtems_time_of_day time;

  time.year = 2026;
  time.month = 6;
  time.day = 15;
  time.hour = 8;
  time.minute = 0;
  time.second = 0;
  time.ticks = 0;

  status = rtems_clock_set( &time );
  assert( status == RTEMS_SUCCESSFUL );

  task_name[ 1 ] = rtems_build_name( 'T', 'A', '1', ' ' );
  task_name[ 2 ] = rtems_build_name( 'T', 'A', '2', ' ' );

  status = rtems_task_create(
    task_name[ 1 ],
    2,
    RTEMS_MINIMUM_STACK_SIZE * 2,
    RTEMS_DEFAULT_MODES,
    RTEMS_FLOATING_POINT,
    &task_id[ 1 ]
  );

  assert( status == RTEMS_SUCCESSFUL );

  status = rtems_task_create(
    task_name[ 2 ],
    2,
    RTEMS_MINIMUM_STACK_SIZE * 2,
    RTEMS_DEFAULT_MODES,
    RTEMS_FLOATING_POINT,
    &task_id[ 2 ]
  );

  assert( status == RTEMS_SUCCESSFUL );
  
  status = rtems_task_start( task_id[ 1 ], task_idle, 0 );
  assert( status == RTEMS_SUCCESSFUL );
  
  status = rtems_task_start( task_id[ 2 ], task_100hz, 0 );
  assert( status == RTEMS_SUCCESSFUL );

  rtems_task_exit();
}

#define CONFIGURE_APPLICATION_NEEDS_CLOCK_DRIVER
#define CONFIGURE_APPLICATION_NEEDS_CONSOLE_DRIVER

#define CONFIGURE_MAXIMUM_TASKS 5
#define CONFIGURE_RTEMS_INIT_TASKS_TABLE

#define CONFIGURE_INIT_TASK_ATTRIBUTES RTEMS_FLOATING_POINT

#define CONFIGURE_MAXIMUM_FILE_DESCRIPTORS 8

#define CONFIGURE_INIT
#define CONFIGURE_INIT_TASK_PRIORITY 3
#include <rtems/confdefs.h>
