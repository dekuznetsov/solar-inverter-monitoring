variable "project_id" {
  description = "GCP project ID"
  type        = string
}

variable "region" {
  description = "GCP region for Cloud Functions"
  type        = string
  default     = "europe-west1"
}

variable "database_location" {
  description = "Firebase RTDB location (europe-west1 or us-central1)"
  type        = string
  default     = "europe-west1"
}

variable "billing_account" {
  description = "GCP billing account ID (required for Blaze plan)"
  type        = string
}

variable "allowed_users" {
  description = "Map of Google UIDs allowed to access the dashboard"
  type        = map(bool)
  default     = {}
}

variable "device_tokens" {
  description = "Map of device tokens for ESP32 auth"
  type = map(object({
    deviceId = string
    name     = string
    active   = bool
  }))
  default = {}
}
