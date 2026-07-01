provider "google-beta" {
  project = var.project_id
  region  = var.region
}

provider "google" {
  project = var.project_id
  region  = var.region
}

# --- GCP Project ---

resource "google_project" "this" {
  project_id      = var.project_id
  name            = "Solar Inverter Monitor"
  billing_account = var.billing_account

  labels = {
    managed-by = "terraform"
  }
}

# --- Enable APIs ---

resource "google_project_service" "apis" {
  for_each = toset([
    "firebase.googleapis.com",
    "firebasedatabase.googleapis.com",
    "identitytoolkit.googleapis.com",
    "firebasehosting.googleapis.com",
    "cloudfunctions.googleapis.com",
    "cloudbuild.googleapis.com",
    "run.googleapis.com",
    "artifactregistry.googleapis.com",
    "eventarc.googleapis.com",
    "storage.googleapis.com",
  ])

  project                    = google_project.this.project_id
  service                    = each.value
  disable_dependent_services = false
  disable_on_destroy         = false
}

# --- Firebase Project ---

resource "google_firebase_project" "this" {
  provider = google-beta
  project  = google_project.this.project_id

  depends_on = [google_project_service.apis]
}

# --- Firebase Web App (for hosting config) ---

resource "google_firebase_web_app" "dashboard" {
  provider     = google-beta
  project      = google_firebase_project.this.project
  display_name = "Solar Inverter Dashboard"
}

data "google_firebase_web_app_config" "dashboard" {
  provider   = google-beta
  project    = google_firebase_project.this.project
  web_app_id = google_firebase_web_app.dashboard.app_id
}

# --- Firebase Auth (Google provider) ---

resource "google_identity_platform_config" "auth" {
  provider = google-beta
  project  = google_firebase_project.this.project

  sign_in {
    allow_duplicate_emails = false

    anonymous {
      enabled = false
    }
  }

  depends_on = [google_project_service.apis]
}

resource "google_identity_platform_default_supported_idp_config" "google" {
  provider = google-beta
  project  = google_firebase_project.this.project
  idp_id   = "google.com"

  client_id     = data.google_firebase_web_app_config.dashboard.oauth_client_id
  client_secret = "" # populated via console or gcloud after apply

  depends_on = [google_identity_platform_config.auth]
}

# --- Firebase Realtime Database ---

resource "google_firebase_database_instance" "rtdb" {
  provider    = google-beta
  project     = google_firebase_project.this.project
  region      = var.database_location
  instance_id = "${var.project_id}-default-rtdb"
  type        = "DEFAULT_DATABASE"

  depends_on = [google_project_service.apis]
}

# --- Storage bucket for Cloud Functions source ---

resource "google_storage_bucket" "functions_source" {
  name                        = "${var.project_id}-gcf-source"
  location                    = var.region
  uniform_bucket_level_access = true
  force_destroy               = true
}

data "archive_file" "functions" {
  type        = "zip"
  source_dir  = "${path.module}/../functions"
  output_path = "${path.module}/.build/functions.zip"
}

resource "google_storage_bucket_object" "functions_zip" {
  name   = "functions-${data.archive_file.functions.output_md5}.zip"
  bucket = google_storage_bucket.functions_source.name
  source = data.archive_file.functions.output_path
}

# --- Cloud Function: authDevice ---

resource "google_cloudfunctions2_function" "auth_device" {
  name     = "authDevice"
  location = var.region

  build_config {
    runtime     = "nodejs18"
    entry_point = "authDevice"

    source {
      storage_source {
        bucket = google_storage_bucket.functions_source.name
        object = google_storage_bucket_object.functions_zip.name
      }
    }
  }

  service_config {
    max_instance_count = 3
    min_instance_count = 0
    available_memory   = "256Mi"
    timeout_seconds    = 30

    environment_variables = {
      FIREBASE_DATABASE_URL = "https://${google_firebase_database_instance.rtdb.instance_id}.${var.database_location}.firebasedatabase.app"
    }

    ingress_settings             = "ALLOW_ALL"
    all_traffic_on_latest_revision = true
  }

  depends_on = [
    google_project_service.apis,
    google_firebase_database_instance.rtdb,
  ]
}

resource "google_cloud_run_service_iam_member" "auth_device_invoker" {
  project  = var.project_id
  location = var.region
  service  = google_cloudfunctions2_function.auth_device.name
  role     = "roles/run.invoker"
  member   = "allUsers"
}

# --- Firebase Hosting ---

resource "google_firebase_hosting_site" "this" {
  provider = google-beta
  project  = google_firebase_project.this.project
  site_id  = var.project_id
}

# --- RTDB seed data: device_tokens ---

resource "google_firebase_database_instance" "seed" {
  count = 0 # placeholder — seeding handled by null_resource below
}

resource "null_resource" "rtdb_seed" {
  count = length(var.device_tokens) > 0 || length(var.allowed_users) > 0 ? 1 : 0

  triggers = {
    tokens = jsonencode(var.device_tokens)
    users  = jsonencode(var.allowed_users)
  }

  provisioner "local-exec" {
    command = <<-EOT
      gcloud config set project ${var.project_id}

      %{for token, data in var.device_tokens~}
      gcloud firebase database:update /device_tokens/${token} --data '${jsonencode(data)}' --instance ${google_firebase_database_instance.rtdb.instance_id} --confirm
      %{endfor~}

      %{for uid, val in var.allowed_users~}
      gcloud firebase database:update /allowed_users/${uid} --data '${val}' --instance ${google_firebase_database_instance.rtdb.instance_id} --confirm
      %{endfor~}
    EOT
  }

  depends_on = [google_firebase_database_instance.rtdb]
}
