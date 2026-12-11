/*********************************************************************************************************************
 *
 * trimesh.cpp
 * 
 * RT_lite
 * Ludovic Blache
 *
 *********************************************************************************************************************/

#include "trimesh.h"

#include "GLtools.h"


TriMesh::TriMesh()
{
    m_TBComputed = false;

    m_bBoxMin = glm::vec3(0.0f, 0.0f, 0.0f);
    m_bBoxMax = glm::vec3(0.0f, 0.0f, 0.0f);
}


TriMesh::TriMesh(bool _normals, bool _texCoords2D, bool _col)
{
    m_TBComputed = false;

    m_bBoxMin = glm::vec3(0.0f, 0.0f, 0.0f);
    m_bBoxMax = glm::vec3(0.0f, 0.0f, 0.0f);
}


TriMesh::~TriMesh()
{
    clear();
}


bool TriMesh::readFile(const std::string& _filename)
{
    if(_filename.substr(_filename.find_last_of(".") + 1) == "obj")
    {
        importOBJ(_filename);
        return true;
    }
    else
    {
        errorLog() << "TriMesh::readFile(): Invalid file extension: only .obj are supported";
    }
    return false;
}



void TriMesh::computeAABB()
{
    if(m_vertices.size() != 0)
    {
        // init values
        glm::vec3 min = m_vertices.at(0);
        glm::vec3 max = m_vertices.at(0);

        for (auto it_v = m_vertices.begin()+1; it_v != m_vertices.end(); ++it_v)
        {
            // Uses GLM's component-wise min and max
            min = glm::min(min, *it_v);
            max = glm::max(max, *it_v);
        }
        m_bBoxMin = min;
        m_bBoxMax = max;
    }
    else
    {
        warningLog() << "TriMesh::computeAABB(): Empty vertices array";
        m_bBoxMin = glm::vec3(0.0f, 0.0f, 0.0f);
        m_bBoxMax = glm::vec3(0.0f, 0.0f, 0.0f);
    }
}


void TriMesh::computeNormals()
{
    m_normals.clear();
    m_normals.resize(m_vertices.size(), glm::vec3(0.0f, 0.0f, 0.0f));

    // Compute per-vertex normals by averaging the unnormalized face normals
    std::int32_t vertexIndex0, vertexIndex1, vertexIndex2;
    glm::vec3 faceNormal;
    for (std::size_t i = 0; i < m_indices.size(); i += 3)
    {
        vertexIndex0 = m_indices.at(i);
        vertexIndex1 = m_indices.at(i + 1);
        vertexIndex2 = m_indices.at(i + 2);

        // compute current face normal
        glm::vec3 faceNormal = glm::cross(m_vertices.at(vertexIndex1) - m_vertices.at(vertexIndex0), m_vertices.at(vertexIndex2) - m_vertices.at(vertexIndex0));
        if (faceNormal != glm::vec3(0.0f))
            faceNormal = glm::normalize(faceNormal);

        // add current face normal to adjacent vertices
        m_normals.at(vertexIndex0) += faceNormal;
        m_normals.at(vertexIndex1) += faceNormal;
        m_normals.at(vertexIndex2) += faceNormal;
    }
    #pragma omp parallel for
    for (std::size_t i = 0; i < m_normals.size(); i++)
    {
        // vertex normal is avg of adjacent faces' normals
        m_normals.at(i) = glm::normalize(m_normals.at(i));
    }
}


void TriMesh::computeTB()
{
    if( m_normals.size() == 0)
    {
        warningLog() << "TriMesh::computeTB(): normals not available"; 
        computeNormals();
    }

    if( m_texcoords.size() != 0)
    {
        m_tangents.resize( m_normals.size() );
        m_bitangents.resize( m_normals.size() );
        //for each triangle
        for (std::size_t i = 0; i < m_indices.size(); i += 3)
        {
            int vertexIndex0 = m_indices.at(i);
            int vertexIndex1 = m_indices.at(i + 1);
            int vertexIndex2 = m_indices.at(i + 2);

            glm::vec3 tangent, bitangent;
            compTandBT( m_vertices.at(vertexIndex1) - m_vertices.at(vertexIndex0), 
                        m_vertices.at(vertexIndex2) - m_vertices.at(vertexIndex0), 
                        glm::vec3( m_texcoords.at(vertexIndex1).x,  m_texcoords.at(vertexIndex1).y, 0.0f ) - glm::vec3( m_texcoords.at(vertexIndex0).x,  m_texcoords.at(vertexIndex0).y, 0.0f ), 
                        glm::vec3( m_texcoords.at(vertexIndex2).x,  m_texcoords.at(vertexIndex2).y, 0.0f ) - glm::vec3( m_texcoords.at(vertexIndex0).x,  m_texcoords.at(vertexIndex0).y, 0.0f ), 
                        tangent, bitangent);
            m_tangents.at(vertexIndex0) = tangent;
            m_bitangents.at(vertexIndex0) = bitangent;
            compTandBT( m_vertices.at(vertexIndex2) - m_vertices.at(vertexIndex1), 
                        m_vertices.at(vertexIndex0) - m_vertices.at(vertexIndex1), 
                        glm::vec3( m_texcoords.at(vertexIndex2).x,  m_texcoords.at(vertexIndex2).y, 0.0f ) - glm::vec3( m_texcoords.at(vertexIndex1).x,  m_texcoords.at(vertexIndex1).y, 0.0f ), 
                        glm::vec3( m_texcoords.at(vertexIndex0).x,  m_texcoords.at(vertexIndex0).y, 0.0f ) - glm::vec3( m_texcoords.at(vertexIndex1).x,  m_texcoords.at(vertexIndex1).y, 0.0f ),
                        tangent, bitangent);
            m_tangents.at(vertexIndex1) = tangent;
            m_bitangents.at(vertexIndex1) = bitangent;
            compTandBT( m_vertices.at(vertexIndex0) - m_vertices.at(vertexIndex2), 
                        m_vertices.at(vertexIndex1) - m_vertices.at(vertexIndex2), 
                        glm::vec3( m_texcoords.at(vertexIndex0).x,  m_texcoords.at(vertexIndex0).y, 0.0f ) - glm::vec3( m_texcoords.at(vertexIndex2).x,  m_texcoords.at(vertexIndex2).y, 0.0f ), 
                        glm::vec3( m_texcoords.at(vertexIndex1).x,  m_texcoords.at(vertexIndex1).y, 0.0f ) - glm::vec3( m_texcoords.at(vertexIndex2).x,  m_texcoords.at(vertexIndex2).y, 0.0f ),
                        tangent, bitangent);
            m_tangents.at(vertexIndex2) = tangent;
            m_bitangents.at(vertexIndex2) = bitangent;
        }
    }
    else
    {
        warningLog() << "TriMesh::computeTB(): texcoords not available"; 
    }
}


/*
 * Read a Mesh from an .obj file. This function can read texture
 * coordinates and/or normals, in addition to vertex positions.
 */
bool TriMesh::importOBJ(const std::string& _filename)
{
    struct uvec3Less 
    {
        bool operator() (const glm::uvec3 &a, const glm::uvec3 &b) const
        {
            return (a.x < b.x) |
                    ((a.x == b.x) & (a.y < b.y)) |
                    ((a.x == b.x) & (a.y == b.y) & (a.z < b.z));
        }
    };
    
    const std::string VERTEX_LINE("v ");
    const std::string TEXCOORD_LINE("vt ");
    const std::string NORMAL_LINE("vn ");
    const std::string FACE_LINE("f ");

    std::string line;
    glm::vec3 vertex;
    glm::vec3 normal;
    glm::vec3 texcoord;
    std::uint32_t vindex[3];
    std::uint32_t tindex[3];
    std::uint32_t nindex[3];

    // Open OBJ file
    std::ifstream f(_filename.c_str());
    if(!f.is_open()) 
    {
        errorLog() << "TriMesh::importOBJ(): Could not open " << _filename;
        return false;
    }

    // First pass: read vertex data into temporary mesh
    std::vector<glm::vec3> vertices;
    std::vector<glm::vec3> normals;
    std::vector<uint32_t> indices;
    std::vector<glm::vec3> texcoords;
    while(!f.eof()) 
    {
        std::getline(f, line);
        if (line.substr(0, 2) == VERTEX_LINE) 
        {
            std::istringstream ss(line.substr(2));
            ss >> vertex.x >> vertex.y >> vertex.z;
            vertices.push_back(vertex);
        }
        else if (line.substr(0, 3) == TEXCOORD_LINE) 
        {
            std::istringstream ss(line.substr(3));
            ss >> texcoord.x >> texcoord.y;// >> texcoord.z;
            texcoords.push_back(texcoord);
        }
        else if (line.substr(0, 3) == NORMAL_LINE) 
        {
            std::istringstream ss(line.substr(3));
            ss >> normal.x >> normal.y >> normal.z;
            normals.push_back(normal);
        }
        else 
        {
            // Ignore line
        }
    }
    
    // Rewind file
    f.clear();
    f.seekg(0);

    // Clear old mesh and pre-allocate space for new mesh data
    m_vertices.clear();
    m_vertices.reserve(vertices.size());
    m_texcoords.clear();
    m_texcoords.reserve(texcoords.size());
    m_normals.clear();
    m_normals.reserve(normals.size());
    m_indices.clear();

    // Set up dictionary for mapping unique tuples to indices
    std::map<glm::uvec3, unsigned, uvec3Less> visited;
    unsigned next_index = 0;
    glm::uvec3 key;

    // Second pass: read faces and construct per-vertex texcoords/normals.
    // Note: OBJ-indices start at one, so we need to subtract indices by one.
    while (!f.eof()) 
    {
        std::getline(f, line);
        if (line.substr(0, 2) == FACE_LINE) 
        {
            if (std::sscanf(line.c_str(), "f %d %d %d", &vindex[0], &vindex[1], &vindex[2]) == 3) 
            {
                for (unsigned int i = 0; i < 3; ++i) 
                {
                    key = glm::uvec3(vindex[i], 0, 0);
                    if (visited.count(key) == 0) 
                    {
                        visited.emplace(key, next_index++);
                        m_vertices.push_back(vertices.at(vindex[i] - 1));
                    }
                    m_indices.push_back(visited.at(key));
                }
            }
            else if (std::sscanf(line.c_str(), "f %d/%d %d/%d %d/%d", &vindex[0], &tindex[0], &vindex[1], &tindex[1], &vindex[2], &tindex[2]) == 6) 
            {
                for (unsigned int i = 0; i < 3; ++i) 
                {
                    key = glm::uvec3(vindex[i], tindex[i], 0);
                    if (visited.count(key) == 0) 
                    {
                        visited.emplace(key, next_index++);
                        m_vertices.push_back(vertices.at(vindex[i] - 1));
                        m_texcoords.push_back( glm::vec2(texcoords.at(tindex[i] - 1).x, texcoords.at(tindex[i] - 1).y) );
                    }
                    m_indices.push_back(visited.at(key));
                }
            }
            else if (std::sscanf(line.c_str(), "f %d//%d %d//%d %d//%d", &vindex[0], &nindex[0], &vindex[1], &nindex[1], &vindex[2], &nindex[2]) == 6) 
            {
                for (unsigned int i = 0; i < 3; ++i) 
                {
                    key = glm::uvec3(vindex[i], nindex[i], 0);
                    if (visited.count(key) == 0) 
                    {
                        visited.emplace(key, next_index++);
                        m_vertices.push_back(vertices.at(vindex[i] - 1));
                        m_normals.push_back(normals.at(nindex[i] - 1));
                    }
                    m_indices.push_back(visited.at(key));
                }
            }
            else if(std::sscanf(line.c_str(), "f %d/%d/%d %d/%d/%d %d/%d/%d", &vindex[0], &tindex[0], &nindex[0], &vindex[1], &tindex[1], &nindex[1], &vindex[2], &tindex[2], &nindex[2]) == 9) 
            {
                for(unsigned int i = 0; i < 3; ++i) 
                {
                    key = glm::uvec3(vindex[i], tindex[i], nindex[i]);
                    if (visited.count(key) == 0) 
                    {
                        visited.emplace(key, next_index++);
                        m_vertices.push_back(vertices.at(vindex[i] - 1));
                        m_texcoords.push_back( glm::vec2(texcoords.at(tindex[i] - 1).x, texcoords.at(tindex[i] - 1).y) );
                        m_normals.push_back(normals.at(nindex[i] - 1));
                    }
                    m_indices.push_back(visited.at(key));
                }
            }
        }
    }

    // Compute normals (if OBJ-file did not contain normals)
    if(m_normals.size() == 0) 
    {
        infoLog() << "TriMesh::importOBJ(): Normals not provided, compute them ";
        computeNormals();
    }

    if(m_texcoords.size() == 0) 
        infoLog() << "TriMesh::importOBJ(): UV coords not provided ";

    return true;
}


/*
 * cf.  http://www.opengl-tutorial.org/intermediate-tutorials/tutorial-13-normal-mapping/
 */
void TriMesh::compTandBT(glm::vec3 _delta_pos1, glm::vec3 _delta_pos2, glm::vec3 _delta_uv1, glm::vec3 _delta_uv2, glm::vec3& _tangent, glm::vec3& _bitangent)
{
    float r = 1.0f / (_delta_uv1.x * _delta_uv2.y - _delta_uv1.y * _delta_uv2.x);
    _tangent = (_delta_pos1 * _delta_uv2.y - _delta_pos2 * _delta_uv1.y) * r;
    _bitangent = (_delta_pos2 * _delta_uv1.x - _delta_pos1 * _delta_uv2.x) * r;

    _tangent = glm::normalize(_tangent);
    _bitangent = glm::normalize(_bitangent);
}


void TriMesh::clear()
{
    m_vertices.clear();
    m_normals.clear();
    m_indices.clear();

    m_colors.clear();
    m_texcoords.clear();
    m_tangents.clear();
    m_bitangents.clear();
}
