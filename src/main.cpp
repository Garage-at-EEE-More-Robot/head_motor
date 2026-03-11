#include <ESP32Servo.h>
#include <Arduino.h>
#include <micro_ros_platformio.h>

#include <rcl/rcl.h>
#include <rclc/rclc.h>
#include <rclc/executor.h>

#include <std_msgs/msg/string.h>  // String message for x and y

#if !defined(MICRO_ROS_TRANSPORT_ARDUINO_SERIAL)
#error This example is only available for Arduino framework with serial transport.
#endif

// Error checking macro
#define RCCHECK(fn) { rcl_ret_t temp_rc = fn; if((temp_rc != RCL_RET_OK)){error_loop();}}
#define RCSOFTCHECK(fn) { rcl_ret_t temp_rc = fn; if((temp_rc != RCL_RET_OK)){}}

// Servo objects and pins
Servo myServoX;  // Create a Servo object for the 'x' motor
Servo myServoY;  // Create a Servo object for the 'y' motor

int servoPinX = 19;  // Pin to which the 'x' servo is connected
int servoPinY = 26;  // Pin to which the 'y' servo is connected

// ROS entities
rcl_publisher_t publisher;
rcl_subscription_t subscription_x;
rcl_subscription_t subscription_y;
rcl_timer_t timer;

// ROS messages
std_msgs__msg__String msg_x;
std_msgs__msg__String msg_y;
std_msgs__msg__String msg_pub;

// ROS support objects
rclc_executor_t executor;
rclc_support_t support;
rcl_allocator_t allocator;
rcl_node_t node;

// Timer period
const int timer_timeout = 1000; // ms

// Error handling function
void error_loop() {
  while(1) {
    Serial.println("Error detected, restarting in 5 seconds...");
    delay(5000);
    ESP.restart();
  }
}

// Timer callback function
void timer_callback(rcl_timer_t * timer, int64_t last_call_time) {
  RCSOFTCHECK(rcl_publish(&publisher, &msg_pub, NULL));
  Serial.println("Published message");
}

// Callback for X direction messages
void message_callback_x(const void * msgin) {
  const std_msgs__msg__String * msg = (const std_msgs__msg__String *)msgin;
  
  Serial.print("X callback triggered with message: ");
  Serial.println(msg->data.data);

  if (strcmp(msg->data.data, "+") == 0) {  // Compare the message data with "+"
    // Increase servoX angle (make sure it doesn't exceed 180)
    int currentAngleX = myServoX.read();
    if (currentAngleX < 170) {
      Serial.print("Current X angle: ");
      Serial.println(currentAngleX);
      myServoX.write(currentAngleX + 10);
    }
  } 
  else if (strcmp(msg->data.data, "-") == 0) {  // Compare the message data with "-"
    // Decrease servoX angle
    int currentAngleX = myServoX.read();
    if (currentAngleX > 70) {
      Serial.print("Current X angle: ");
      Serial.println(currentAngleX);
      myServoX.write(currentAngleX - 10);
    }
  }
}

// Callback for Y direction messages
void message_callback_y(const void * msgin) {
  const std_msgs__msg__String * msg = (const std_msgs__msg__String *)msgin;
  
  Serial.print("Y callback triggered with message: ");
  Serial.println(msg->data.data);

  if (strcmp(msg->data.data, "+") == 0) {  // Compare the message data with "+"
    // Increase servoY angle (make sure it doesn't exceed 180)
    int currentAngleY = myServoY.read();
    if (currentAngleY < 170) {
      Serial.print("Current Y angle: ");
      Serial.println(currentAngleY);
      myServoY.write(currentAngleY + 3);
    }
  } 
  else if (strcmp(msg->data.data, "-") == 0) {  // Compare the message data with "-"
    // Decrease servoY angle (make sure it doesn't go below 0)
    int currentAngleY = myServoY.read();
    if (currentAngleY > 50) {
      Serial.print("Current Y angle: ");
      Serial.println(currentAngleY);
      myServoY.write(currentAngleY - 3);
    }
  }
}

void setup() {
  // Configure serial transport
  Serial.begin(115200);
  
  // Initialize servos
  myServoX.attach(servoPinX);
  myServoY.attach(servoPinY);
  
  // Set initial positions
  myServoX.write(100);
  myServoY.write(100);
  
  Serial.println("Servos initialized!");
  
  set_microros_serial_transports(Serial);
  delay(2000);

  allocator = rcl_get_default_allocator();

  // Initialize memory for messages
  msg_x.data.capacity = 100;
  msg_x.data.size = 0;
  msg_x.data.data = (char *) malloc(msg_x.data.capacity * sizeof(char));

  msg_y.data.capacity = 100;
  msg_y.data.size = 0;
  msg_y.data.data = (char *) malloc(msg_y.data.capacity * sizeof(char));
  
  msg_pub.data.capacity = 100;
  msg_pub.data.size = 0;
  msg_pub.data.data = (char *) malloc(msg_pub.data.capacity * sizeof(char));
  snprintf(msg_pub.data.data, msg_pub.data.capacity, "ESP32 servo controller");
  msg_pub.data.size = strlen(msg_pub.data.data);

  // Create init_options
  RCCHECK(rclc_support_init(&support, 0, NULL, &allocator));

  // Create node
  RCCHECK(rclc_node_init_default(&node, "micro_ros_platformio_node", "", &support));

  // Create publisher
  RCCHECK(rclc_publisher_init_default(
    &publisher,
    &node,
    ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, String),
    "micro_ros_platformio_node_publisher"));

  // Create subscriptions for x and y
  RCCHECK(rclc_subscription_init_default(
    &subscription_x,
    &node,
    ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, String),
    "/face_direction_x"));
    
  RCCHECK(rclc_subscription_init_default(
    &subscription_y,
    &node,
    ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, String),
    "/face_direction_y"));

  // Create timer
  RCCHECK(rclc_timer_init_default(
    &timer,
    &support,
    RCL_MS_TO_NS(timer_timeout),
    timer_callback));

  // Create executor
  RCCHECK(rclc_executor_init(&executor, &support.context, 3, &allocator));
  
  // Add entities to executor
  RCCHECK(rclc_executor_add_timer(&executor, &timer));
  RCCHECK(rclc_executor_add_subscription(&executor, &subscription_x, &msg_x, &message_callback_x, ON_NEW_DATA));
  RCCHECK(rclc_executor_add_subscription(&executor, &subscription_y, &msg_y, &message_callback_y, ON_NEW_DATA));
  
  Serial.println("MicroROS initialized successfully");
}

void loop() {
  Serial.println("Spinning executor...");
  RCCHECK(rclc_executor_spin_some(&executor, RCL_MS_TO_NS(100)));
  delay(100);
}
