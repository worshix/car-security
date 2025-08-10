from fastapi import FastAPI, File, Form, UploadFile
from fastapi.responses import JSONResponse
from pydantic import BaseModel
import os
from datetime import datetime
from typing import Union, Optional
from tinydb import TinyDB
from uuid import uuid4


app = FastAPI(title="ESP32-CAM Project API")

# Create uploads directory if it doesn't exist
UPLOADS_DIR = "uploads"
os.makedirs(UPLOADS_DIR, exist_ok=True)

# Initialize TinyDB
db = TinyDB('images_db.json')

class ImageData(BaseModel):
    image: bytes  # Direct image bytes
    timestamp: Optional[Union[str, int]] = None  # Can be string or number from millis()

@app.get("/")
async def health_check():
    return {"status": "API is running", "message": "Ready to receive images from ESP32-CAM"}


@app.post("/images")
async def upload_image(
    file: UploadFile = File(...),
    location: str = Form(...)
):
    try:
        # Generate unique filename based on timestamp + UUID
        ext = os.path.splitext(file.filename)[1] or ".jpg"
        unique_filename = f"{datetime.utcnow().strftime('%Y%m%d_%H%M%S')}_{uuid4().hex[:6]}{ext}"
        
        file_path = os.path.join(UPLOADS_DIR, unique_filename)

        # Save image to disk
        with open(file_path, "wb") as f:
            f.write(await file.read())

        # Save metadata to TinyDB
        db.insert({
            "filename": unique_filename,
            "path": file_path,
            "timestamp": datetime.utcnow().isoformat(),
            "location": location
        })

        return JSONResponse(
            content={"message": "Image uploaded successfully", "filename": unique_filename, "location": location},
            status_code=200
        )

    except Exception as e:
        return JSONResponse(
            content={"error": str(e)},
            status_code=500
        )
                
@app.get("/images")
async def list_images():
    """Get list of all stored images"""
    try:
        all_images = db.all()
        return {
            "status": "success",
            "count": len(all_images),
            "images": all_images
        }
    except Exception as e:
        return {"status": "error", "message": str(e)}

@app.get("/images/latest")
async def get_latest_image():
    """Get the most recently stored image"""
    try:
        all_images = db.all()
        if not all_images:
            return {"status": "error", "message": "No images found"}
        
        # Sort by created_at timestamp and get the latest
        latest_image = max(all_images, key=lambda x: x.get('created_at', 0))
        return {
            "status": "success",
            "image": latest_image
        }
    except Exception as e:
        return {"status": "error", "message": str(e)}

@app.delete("/images/{record_id}")
async def delete_image(record_id: int):
    """Delete an image by record ID"""
    try:
        # Find the record
        doc = db.get(doc_id=record_id)
        if not doc:
            return {"status": "error", "message": "Image record not found"}
        
        # Delete the physical file if it exists
        image_path = doc.get('image_path')
        if image_path and os.path.exists(image_path):
            os.remove(image_path)
            print(f"Deleted file: {image_path}")
        
        # Remove from database
        db.remove(doc_ids=[record_id])
        
        return {
            "status": "success",
            "message": f"Image record {record_id} deleted successfully"
        }
    except Exception as e:
        return {"status": "error", "message": str(e)}

if __name__ == "__main__":
    import uvicorn
    uvicorn.run(app, host="0.0.0.0", port=8000)
