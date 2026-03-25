#include <ESP32Servo.h>
#include <Arduino.h>
#include <micro_ros_platformio.h>
#include <Wire.h>
#include <U8g2lib.h>

#include <rcl/rcl.h>
#include <rmw_microros/rmw_microros.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>

#include <std_msgs/msg/string.h> 
#include <std_msgs/msg/int32.h>  

#if !defined(MICRO_ROS_TRANSPORT_ARDUINO_SERIAL)
#error This example is only available for Arduino framework with serial transport.
#endif

// Error checking macro
#define RCCHECK(fn) { rcl_ret_t temp_rc = fn; if((temp_rc != RCL_RET_OK)){error_loop();}}
#define RCSOFTCHECK(fn) { rcl_ret_t temp_rc = fn; if((temp_rc != RCL_RET_OK)){}}

// --- Hardware Configuration ---
Servo myServoX; 
Servo myServoY;
int servoPinX = 25; 
int servoPinY = 26; 

#define SDA_LEFT 18  
#define SCL_LEFT 19  
#define SDA_RIGHT 21 
#define SCL_RIGHT 22 

// --- OLED Initializations ---
U8G2_SSD1309_128X64_NONAME2_F_HW_I2C u8g2_left(U8G2_R0, U8X8_PIN_NONE);
U8G2_SSD1309_128X64_NONAME2_F_SW_I2C u8g2_right(U8G2_R0, SCL_RIGHT, SDA_RIGHT, U8X8_PIN_NONE);

// --- Animation Globals ---
int current_expression = 0;
int normal_eye_y_offset = 0;

// --- ROS Entities ---
rcl_publisher_t status_publisher;
rcl_subscription_t servo_x_subscription;
rcl_subscription_t servo_y_subscription;
rcl_subscription_t eyes_subscription;
rcl_timer_t timer;

std_msgs__msg__Int32 msg_x;
std_msgs__msg__Int32 msg_y;
std_msgs__msg__String msg_status;
std_msgs__msg__Int32 msg_eyes;

rclc_executor_t executor;
rclc_support_t support;
rcl_allocator_t allocator;
rcl_node_t node;

const int timer_timeout = 1000;

// Include your local bitmaps
#include "eye_bitmaps.h"

// --- Display Helper Functions ---

void displayLeftEyeExpression(int expression) {
    u8g2_left.clearBuffer();
    u8g2_left.setFontMode(1);
    u8g2_left.setBitmapMode(1);
    switch (expression) {
        case 0: u8g2_left.drawXBM(33, normal_eye_y_offset, 62, 61, normal_eye_1); break;
        case 1: u8g2_left.drawXBM(30, 6 + normal_eye_y_offset, 68, 52, happy_left); break;
        case 2: u8g2_left.drawXBM(42, 5 + normal_eye_y_offset, 44, 54, sad_left); break;
        case 3: u8g2_left.drawXBM(32, 0 + normal_eye_y_offset, 64, 64, angry_left); break;        
        case 4: u8g2_left.drawXBM(38, 7 + normal_eye_y_offset, 53, 51, confused_left); break;
        case 5: u8g2_left.drawXBM(40, 8 + normal_eye_y_offset, 48, 49, shocked_left); break;
        case 6: u8g2_left.drawXBM(28, 0 + normal_eye_y_offset, 73, 64, love); break;
        case 7: u8g2_left.drawXBM(27, 6 + normal_eye_y_offset, 74, 52, shy_left); break;
    }
    u8g2_left.sendBuffer();
}

void displayRightEyeExpression(int expression) {
    u8g2_right.clearBuffer();
    u8g2_right.setFontMode(1);
    u8g2_right.setBitmapMode(1);
    switch (expression) {
        case 0: u8g2_right.drawXBM(33, normal_eye_y_offset, 62, 61, normal_eye_1); break;
        case 1: u8g2_right.drawXBM(30, 6 + normal_eye_y_offset, 68, 52, happy_right); break;
        case 2: u8g2_right.drawXBM(42, 5 + normal_eye_y_offset, 44, 54, sad_right); break;
        case 3: u8g2_right.drawXBM(32, 0 + normal_eye_y_offset, 64, 64, angry_right); break;
        case 4: u8g2_right.drawXBM(38, 7 + normal_eye_y_offset, 53, 51, confused_right); break;
        case 5: u8g2_right.drawXBM(40, 8 + normal_eye_y_offset, 48, 49, shocked_right); break;
        case 6: u8g2_right.drawXBM(28, 0 + normal_eye_y_offset, 73, 64, love); break;
        case 7: u8g2_right.drawXBM(27, 6 + normal_eye_y_offset, 74, 52, shy_right); break;
    }
    u8g2_right.sendBuffer();
}

void displayBothEyesExpression(int expression) {
    displayLeftEyeExpression(expression);
    displayRightEyeExpression(expression);
    current_expression = expression;
}

// --- ROS Callbacks ---

void error_loop() {
  while(1) {
    delay(5000);
    ESP.restart();
  }
}

void timer_callback(rcl_timer_t * timer, int64_t last_call_time) {
  snprintf(msg_status.data.data, msg_status.data.capacity, "Expression: %d", current_expression);
  msg_status.data.size = strlen(msg_status.data.data);
  RCSOFTCHECK(rcl_publish(&status_publisher, &msg_status, NULL));
}

void servo_x_callback(const void * msgin) {
  const std_msgs__msg__Int32 * msg = (const std_msgs__msg__Int32 *)msgin;
  int targetAngleX = msg->data;
  if (targetAngleX >= 70 && targetAngleX <= 170) {
    myServoX.write(targetAngleX);
  }
}

void servo_y_callback(const void * msgin) {
  const std_msgs__msg__Int32 * msg = (const std_msgs__msg__Int32 *)msgin;
  int targetAngleY = msg->data;
  if (targetAngleY >= 20 && targetAngleY <= 190) { // Range matched from python node
    myServoY.write(targetAngleY);
  }
}

void eyes_callback(const void *msg_in) {
    const std_msgs__msg__Int32 *msg = (const std_msgs__msg__Int32 *)msg_in;
    // FIX: Update the display when the message arrives
    displayBothEyesExpression(msg->data);
}

// --- Setup & Loop ---

void setup() {
  // Serial only for pre-micro-ROS setup
  Serial.begin(115200);
  
  myServoX.attach(servoPinX);
  myServoY.attach(servoPinY);
  myServoX.write(100);
  myServoY.write(100);
  
  Wire.begin(SDA_LEFT, SCL_LEFT);
  u8g2_left.begin();
  u8g2_right.begin();
  displayBothEyesExpression(0);
  
  set_microros_serial_transports(Serial);
  delay(2000);

  allocator = rcl_get_default_allocator();
  
  // Malloc for string buffers
  msg_status.data.capacity = 100;
  msg_status.data.data = (char *) malloc(msg_status.data.capacity * sizeof(char));
  // Int32 messages for msg_x and msg_y do not require dynamic memory allocation

  RCCHECK(rclc_support_init(&support, 0, NULL, &allocator));
  RCCHECK(rclc_node_init_default(&node, "combined_robot_controller", "", &support));

  RCCHECK(rclc_publisher_init_default(&status_publisher, &node,
    ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, String), "combined_robot_status"));

  RCCHECK(rclc_subscription_init_default(&servo_x_subscription, &node,
    ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32), "servo_x_angle"));
    
  RCCHECK(rclc_subscription_init_default(&servo_y_subscription, &node,
    ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32), "servo_y_angle"));
    
  RCCHECK(rclc_subscription_init_default(&eyes_subscription, &node,
    ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, Int32), "eye_expression"));

  RCCHECK(rclc_timer_init_default(&timer, &support, RCL_MS_TO_NS(timer_timeout), timer_callback));

  // Executor with capacity for 4 handles (1 timer + 3 subscriptions)
  RCCHECK(rclc_executor_init(&executor, &support.context, 4, &allocator));
  RCCHECK(rclc_executor_add_timer(&executor, &timer));
  RCCHECK(rclc_executor_add_subscription(&executor, &servo_x_subscription, &msg_x, &servo_x_callback, ON_NEW_DATA));
  RCCHECK(rclc_executor_add_subscription(&executor, &servo_y_subscription, &msg_y, &servo_y_callback, ON_NEW_DATA));
  RCCHECK(rclc_executor_add_subscription(&executor, &eyes_subscription, &msg_eyes, &eyes_callback, ON_NEW_DATA));
}

void loop() {
  static unsigned long last_ping_time = 0;
  
  // Ping the micro-ROS agent every 1000ms to check connection
  if (millis() - last_ping_time > 1000) {
    last_ping_time = millis();
    // If agent disconnects (e.g., node was killed), rmw_uros_ping_agent fails
    if (rmw_uros_ping_agent(100, 2) != RCL_RET_OK) {
      error_loop(); // Call error_loop to reboot ESP and reset connection cleanly
    }
  }

  // Keep the loop clean of Serial.print to maintain the micro-ROS data stream
  RCSOFTCHECK(rclc_executor_spin_some(&executor, RCL_MS_TO_NS(100)));
  delay(10);
}