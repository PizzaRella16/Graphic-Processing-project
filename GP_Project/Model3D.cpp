#include "Model3D.hpp"

namespace gps {

	void Model3D::LoadModel(std::string fileName) {

        std::string basePath = fileName.substr(0, fileName.find_last_of('/')) + "/";
		ReadOBJ(fileName, basePath);
	}

    void Model3D::LoadModel(std::string fileName, std::string basePath)	{

		ReadOBJ(fileName, basePath);
	}

	// Draw each mesh from the model
	void Model3D::Draw(gps::Shader shaderProgram) {

		for (int i = 0; i < meshes.size(); i++)
			meshes[i].Draw(shaderProgram);
	}

	// Does the parsing of the .obj file and fills in the data structure
	void Model3D::ReadOBJ(std::string fileName, std::string basePath) {

        std::cout << "Loading : " << fileName << std::endl;
		tinyobj::attrib_t attrib;
		std::vector<tinyobj::shape_t> shapes;
		std::vector<tinyobj::material_t> materials;

		std::string err;
		bool ret = tinyobj::LoadObj(&attrib, &shapes, &materials, &err, fileName.c_str(), basePath.c_str(), GL_TRUE);

		if (!err.empty()) {

			// `err` may contain warning message.
			std::cerr << err << std::endl;
		}

		if (!ret) {

			exit(1);
		}

		std::cout << "# of shapes    : " << shapes.size() << std::endl;
		std::cout << "# of materials : " << materials.size() << std::endl;
		std::cout << "(loader v2: one mesh per material)" << std::endl;

		// Loop over shapes
		for (size_t s = 0; s < shapes.size(); s++) {

			// One OBJ object ("o house") can switch material many times with "usemtl".
			// tinyobj stores the material of every face in mesh.material_ids[f], so we
			// group the faces by material and build one gps::Mesh per group.
			// (Reading only material_ids[0] would paint the whole object with its first texture.)
			std::map<int, std::vector<gps::Vertex>> verticesByMaterial;
			std::map<int, std::vector<GLuint>> indicesByMaterial;

			// Loop over faces(polygon)
			size_t index_offset = 0;
			for (size_t f = 0; f < shapes[s].mesh.num_face_vertices.size(); f++) {

				int fv = shapes[s].mesh.num_face_vertices[f];

				int faceMaterial = -1;
				if (f < shapes[s].mesh.material_ids.size()) {
					faceMaterial = shapes[s].mesh.material_ids[f];
				}
				std::vector<gps::Vertex>& vertices = verticesByMaterial[faceMaterial];
				std::vector<GLuint>& indices = indicesByMaterial[faceMaterial];

				// Loop over vertices in the face.
				for (size_t v = 0; v < fv; v++) {

					// access to vertex
					tinyobj::index_t idx = shapes[s].mesh.indices[index_offset + v];

					float vx = attrib.vertices[3 * idx.vertex_index + 0];
					float vy = attrib.vertices[3 * idx.vertex_index + 1];
					float vz = attrib.vertices[3 * idx.vertex_index + 2];
					float nx = 0.0f;
					float ny = 1.0f;
					float nz = 0.0f;
					float tx = 0.0f;
					float ty = 0.0f;

					if (idx.normal_index != -1) {

						nx = attrib.normals[3 * idx.normal_index + 0];
						ny = attrib.normals[3 * idx.normal_index + 1];
						nz = attrib.normals[3 * idx.normal_index + 2];
					}

					if (idx.texcoord_index != -1) {

						tx = attrib.texcoords[2 * idx.texcoord_index + 0];
						ty = attrib.texcoords[2 * idx.texcoord_index + 1];
					}

					gps::Vertex currentVertex;
					currentVertex.Position = glm::vec3(vx, vy, vz);
					currentVertex.Normal = glm::vec3(nx, ny, nz);
					currentVertex.TexCoords = glm::vec2(tx, ty);

					indices.push_back((GLuint)vertices.size());
					vertices.push_back(currentVertex);
				}

				index_offset += fv;
			}

			// Build one mesh for every material used by this shape
			for (auto& group : verticesByMaterial) {

				int materialId = group.first;
				std::vector<gps::Vertex>& vertices = group.second;
				std::vector<GLuint>& indices = indicesByMaterial[materialId];
				std::vector<gps::Texture> textures;

				if (vertices.empty()) {
					continue;
				}

				// Default colours if the face has no material at all
				glm::vec3 diffuseColor(0.8f);
				glm::vec3 specularColor(0.0f);

				if (materialId >= 0 && materialId < (int)materials.size()) {

					const tinyobj::material_t& mat = materials[materialId];
					diffuseColor = glm::vec3(mat.diffuse[0], mat.diffuse[1], mat.diffuse[2]);
					specularColor = glm::vec3(mat.specular[0], mat.specular[1], mat.specular[2]);

					//ambient texture
					if (!mat.ambient_texname.empty()) {
						textures.push_back(LoadTexture(basePath + mat.ambient_texname, "ambientTexture"));
					}

					//diffuse texture
					if (!mat.diffuse_texname.empty()) {
						textures.push_back(LoadTexture(basePath + mat.diffuse_texname, "diffuseTexture"));
					}

					//specular texture
					if (!mat.specular_texname.empty()) {
						textures.push_back(LoadTexture(basePath + mat.specular_texname, "specularTexture"));
					}
				}

				// The shader always samples diffuseTexture and specularTexture.
				// If the .mtl has no image for them, use a 1x1 texture filled with
				// the material colour (Kd / Ks), so the mesh is not black.
				if (!HasTextureOfType(textures, "diffuseTexture")) {
					textures.push_back(CreateColorTexture(diffuseColor, "diffuseTexture"));
				}
				if (!HasTextureOfType(textures, "specularTexture")) {
					textures.push_back(CreateColorTexture(specularColor, "specularTexture"));
				}

				meshes.push_back(gps::Mesh(vertices, indices, textures));
			}
		}
	}

	bool Model3D::HasTextureOfType(const std::vector<gps::Texture>& textures, const std::string& type) {

		for (size_t i = 0; i < textures.size(); i++) {
			if (textures[i].type == type) {
				return true;
			}
		}
		return false;
	}

	// Creates (once) a 1x1 texture with a single colour, for materials without an image
	gps::Texture Model3D::CreateColorTexture(glm::vec3 color, std::string type) {

		unsigned char pixel[4] = {
			(unsigned char)(glm::clamp(color.r, 0.0f, 1.0f) * 255.0f),
			(unsigned char)(glm::clamp(color.g, 0.0f, 1.0f) * 255.0f),
			(unsigned char)(glm::clamp(color.b, 0.0f, 1.0f) * 255.0f),
			255
		};

		// a fake "path" so the same colour is reused, and deleted in the destructor
		std::string key = "#color " + std::to_string(pixel[0]) + " " + std::to_string(pixel[1]) + " " + std::to_string(pixel[2]) + " " + type;

		for (size_t i = 0; i < loadedTextures.size(); i++) {
			if (loadedTextures[i].path == key) {
				return loadedTextures[i];
			}
		}

		GLuint textureID;
		glGenTextures(1, &textureID);
		glBindTexture(GL_TEXTURE_2D, textureID);
		// Kd/Ks from Blender are already linear values, so no GL_SRGB here
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glBindTexture(GL_TEXTURE_2D, 0);

		gps::Texture texture;
		texture.id = textureID;
		texture.type = type;
		texture.path = key;
		loadedTextures.push_back(texture);

		return texture;
	}

	// Retrieves a texture associated with the object - by its name and type
	gps::Texture Model3D::LoadTexture(std::string path, std::string type) {

			for (int i = 0; i < loadedTextures.size(); i++) {

				if (loadedTextures[i].path == path && loadedTextures[i].type == type)	{

					//already loaded texture
					return loadedTextures[i];
				}
			}

			gps::Texture currentTexture;
			currentTexture.id = ReadTextureFromFile(path.c_str());
			currentTexture.type = std::string(type);
			currentTexture.path = path;

			loadedTextures.push_back(currentTexture);

			return currentTexture;
		}

	// Reads the pixel data from an image file and loads it into the video memory
	GLuint Model3D::ReadTextureFromFile(const char* file_name) {

		int x, y, n;
		int force_channels = 4;
		unsigned char* image_data = stbi_load(file_name, &x, &y, &n, force_channels);

		if (!image_data) {
			fprintf(stderr, "ERROR: could not load %s\n", file_name);
			return false;
		}
		// NPOT check
		if ((x & (x - 1)) != 0 || (y & (y - 1)) != 0) {
			fprintf(
				stderr, "WARNING: texture %s is not power-of-2 dimensions\n", file_name
			);
		}

		int width_in_bytes = x * 4;
		unsigned char *top = NULL;
		unsigned char *bottom = NULL;
		unsigned char temp = 0;
		int half_height = y / 2;

		for (int row = 0; row < half_height; row++) {

			top = image_data + row * width_in_bytes;
			bottom = image_data + (y - row - 1) * width_in_bytes;

			for (int col = 0; col < width_in_bytes; col++) {

				temp = *top;
				*top = *bottom;
				*bottom = temp;
				top++;
				bottom++;
			}
		}

		GLuint textureID;
		glGenTextures(1, &textureID);
		glBindTexture(GL_TEXTURE_2D, textureID);
		glTexImage2D(
			GL_TEXTURE_2D,
			0,
			GL_SRGB, //GL_SRGB,//GL_RGBA,
			x,
			y,
			0,
			GL_RGBA,
			GL_UNSIGNED_BYTE,
			image_data
		);
		glGenerateMipmap(GL_TEXTURE_2D);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

		// Anisotropic filtering: keeps textures sharp when seen at a grazing angle
		// (e.g. the ground stretching toward the horizon). Mipmapping alone blurs it.
		if (GLEW_EXT_texture_filter_anisotropic) {
			GLfloat maxAniso = 1.0f;
			glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAniso);
			glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, std::min(16.0f, maxAniso));
		}
		glBindTexture(GL_TEXTURE_2D, 0);

		return textureID;
	}

	Model3D::~Model3D() {

        for (size_t i = 0; i < loadedTextures.size(); i++) {

            glDeleteTextures(1, &loadedTextures.at(i).id);
        }

        for (size_t i = 0; i < meshes.size(); i++) {

            GLuint VBO = meshes.at(i).getBuffers().VBO;
            GLuint EBO = meshes.at(i).getBuffers().EBO;
            GLuint VAO = meshes.at(i).getBuffers().VAO;
            glDeleteBuffers(1, &VBO);
            glDeleteBuffers(1, &EBO);
            glDeleteVertexArrays(1, &VAO);
        }
	}
}
