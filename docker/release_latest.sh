#!/bin/bash

PROJECT_ID=minion-474717
REGION=us-west1
REPO_NAME=minion
IMAGE_NAME=minion

# Tag the :latest image as :release
gcloud container images add-tag \
  gcr.io/${PROJECT_ID}/${IMAGE_NAME}:latest \
  gcr.io/${PROJECT_ID}/${IMAGE_NAME}:release \
  --quiet

# Update VM to use :release
gcloud compute instances update-container web-server \
    --project=${PROJECT_ID} \
    --zone=us-west1-b \
    --container-image=gcr.io/${PROJECT_ID}/${IMAGE_NAME}:release

echo "Successfully tagged latest as release."
