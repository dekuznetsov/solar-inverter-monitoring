output "project_id" {
  value = google_project.this.project_id
}

output "firebase_config" {
  description = "Firebase web app config for index.html"
  value = {
    apiKey        = data.google_firebase_web_app_config.dashboard.api_key
    authDomain    = "${var.project_id}.firebaseapp.com"
    databaseURL   = "https://${google_firebase_database_instance.rtdb.instance_id}.${var.database_location}.firebasedatabase.app"
    projectId     = var.project_id
    storageBucket = "${var.project_id}.firebasestorage.app"
    appId         = google_firebase_web_app.dashboard.app_id
  }
}

output "auth_device_url" {
  description = "Cloud Function URL for ESP32 captive portal config"
  value       = google_cloudfunctions2_function.auth_device.url
}

output "hosting_url" {
  description = "Firebase Hosting URL"
  value       = "https://${var.project_id}.web.app"
}

output "database_url" {
  description = "Realtime Database URL"
  value       = "https://${google_firebase_database_instance.rtdb.instance_id}.${var.database_location}.firebasedatabase.app"
}
